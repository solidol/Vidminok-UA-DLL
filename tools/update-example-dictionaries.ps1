$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sources = 'given_names.tsv', 'surnames.tsv', 'grammar_forms.tsv' | ForEach-Object {
    Join-Path $root "data/$_"
}

# Update local examples where a runtime DLL has already been deployed.
# Оновлюємо локальні зразки, до яких уже скопійовано DLL.
Get-ChildItem -LiteralPath (Join-Path $root 'examples') -Recurse -File -Filter 'g_case.dll' |
    ForEach-Object {
        $destination = Join-Path $_.DirectoryName 'data'
        New-Item -Path $destination -ItemType Directory -Force | Out-Null
        Copy-Item -LiteralPath $sources -Destination $destination -Force
    }
