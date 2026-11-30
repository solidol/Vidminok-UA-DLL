$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root 'data/extended_names.tsv'

# Update local examples where a runtime DLL has already been deployed.
# Оновлюємо локальні зразки, до яких уже скопійовано DLL.
Get-ChildItem -LiteralPath (Join-Path $root 'examples') -Recurse -File -Filter 'g_case.dll' |
    ForEach-Object {
        $destination = Join-Path $_.DirectoryName 'data'
        New-Item -Path $destination -ItemType Directory -Force | Out-Null
        Copy-Item -LiteralPath $source -Destination (Join-Path $destination 'exceptions.txt') -Force
    }
