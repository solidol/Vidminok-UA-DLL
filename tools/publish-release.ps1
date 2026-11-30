param([Parameter(Mandatory = $true)][string]$Notes)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = [regex]::Match([IO.File]::ReadAllText((Join-Path $root 'CMakeLists.txt')),
    'project\(GCase VERSION ([\d.]+)').Groups[1].Value
if (!$version) { throw 'GCase version is missing' }
$tag = "v$version"
$assets = @{}
$repository = 'solidol/Vidminok-UA-DLL'
$api = "https://api.github.com/repos/$repository"
$assetDirectory = Join-Path $root "build/release/$version"
foreach ($arch in 'x86', 'x64') {
    $assets[$arch] = Get-Item -LiteralPath (Join-Path $assetDirectory "GCase-$version-$arch.zip")
}

function Invoke-Git {
    & git -C $root -c "safe.directory=$($root.Replace('\','/'))" -c http.sslBackend=schannel @args
    if ($LASTEXITCODE) { throw "Git failed: $($args[0])" }
}

$env:GIT_TERMINAL_PROMPT = '0'
$credentials = @('protocol=https', 'host=github.com', "path=$repository.git", '') |
    git -C $root -c credential.interactive=never credential fill 2>$null
$passwordLine = $credentials | Where-Object { $_ -like 'password=*' } | Select-Object -First 1
if (-not $passwordLine) { throw 'No GitHub credential available' }
$headers = @{
    Authorization = 'Bearer ' + $passwordLine.Substring(9)
    Accept = 'application/vnd.github+json'
    'X-GitHub-Api-Version' = '2022-11-28'
}
$null = Invoke-RestMethod -Method Get -Uri $api -Headers $headers
$baseLine = Invoke-Git ls-remote origin refs/heads/main
$base = ($baseLine -split '\s+')[0]
if ($base -ne (Invoke-Git rev-parse origin/main)) { throw 'The remote main branch advanced' }

# Keep the workbook and its local commit history out of the release source.
# Залишаємо книгу та її локальну історію поза вихідним кодом випуску.
$env:GIT_INDEX_FILE = Join-Path $assetDirectory ('release-index-' + [guid]::NewGuid())
try {
    Invoke-Git read-tree HEAD
    Invoke-Git update-index --force-remove -- examples/mso/data.xlsm
    $tree = Invoke-Git write-tree
} finally {
    Remove-Item -LiteralPath $env:GIT_INDEX_FILE -ErrorAction SilentlyContinue
    Remove-Item Env:GIT_INDEX_FILE
}

$releaseCommit = Invoke-Git commit-tree $tree -p $base -m "Release GCase $version"
if (Invoke-Git ls-tree -r --name-only $releaseCommit -- examples/mso/data.xlsm) {
    throw 'Private workbook found in release source'
}
Invoke-Git tag $tag $releaseCommit
Invoke-Git push --atomic origin "$($releaseCommit):refs/heads/main" "refs/tags/$tag"

$payload = @{ tag_name = $tag; name = "GCase $version"; body = $Notes; draft = $true } | ConvertTo-Json
$release = Invoke-RestMethod -Method Post -Uri "$api/releases" -Headers $headers -ContentType 'application/json; charset=utf-8' -Body ([Text.Encoding]::UTF8.GetBytes($payload))
$upload = $release.upload_url -replace '\{.*$', ''
foreach ($architecture in 'x86', 'x64') {
    $file = $assets[$architecture]
    $asset = Invoke-RestMethod -Method Post -Uri "$($upload)?name=$($file.Name)" -Headers $headers -ContentType 'application/zip' -InFile $file.FullName
    if ($asset.state -ne 'uploaded' -or $asset.size -ne $file.Length) {
        throw "Upload incomplete: $($file.Name)"
    }
}

$published = Invoke-RestMethod -Method Patch -Uri "$api/releases/$($release.id)" -Headers $headers -ContentType 'application/json' -Body '{"draft":false}'
if ($published.draft -or @($published.assets).Count -ne 2) { throw 'Release verification failed' }
$published.html_url
$published.assets | Select-Object name,browser_download_url
