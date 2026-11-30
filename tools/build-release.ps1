param([string]$CMake = 'cmake')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = [regex]::Match(
    [IO.File]::ReadAllText((Join-Path $root 'CMakeLists.txt')),
    'project\(GCase VERSION ([\d.]+)').Groups[1].Value
if (!$version) { throw 'GCase version is missing' }
$output = Join-Path $root "build/release/$version"

function Invoke-CMake {
    & $CMake @args
    if ($LASTEXITCODE) { throw "CMake failed ($LASTEXITCODE)" }
}

foreach ($architecture in 'x86', 'x64') {
    $platform = @{ x86 = 'Win32'; x64 = 'x64' }[$architecture]
    $build = Join-Path $root "build/probe-$platform"
    $install = Join-Path $output $architecture
    Invoke-CMake -S $root -B $build -G 'Visual Studio 17 2022' -A "$platform,version=10.0.22621.0"
    Invoke-CMake --build $build --config Release --target g_case_runtime_dictionary g_case_office g_case_decline padeg_ua
    Invoke-CMake --install $build --config Release --prefix $install

    # Verify the deployed dictionary before archiving the runtime.
    # Перевіряємо встановлений словник перед пакуванням бібліотек.
    foreach ($name in 'given_names.tsv', 'surnames.tsv', 'grammar_forms.tsv') {
        if ((Get-FileHash (Join-Path $install "bin/data/$name")).Hash -ne
            (Get-FileHash (Join-Path $root "data/$name")).Hash) {
            throw "Dictionary mismatch for $architecture ($name)"
        }
    }
    Push-Location $install
    try {
        Invoke-CMake -E tar cf "../GCase-$version-$architecture.zip" --format=zip README.md bin bindings data docs examples include
    } finally { Pop-Location }
}

& (Join-Path $PSScriptRoot 'update-example-dictionaries.ps1')
