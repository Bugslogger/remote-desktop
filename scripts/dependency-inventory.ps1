[CmdletBinding()]
param([string]$OutputPath = '.local/security/dependencies.json')
$ErrorActionPreference = 'Stop'
$workspace = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $workspace
try {
    $raw = & cargo metadata --locked --format-version 1
    if ($LASTEXITCODE -ne 0) { throw 'cargo metadata failed; inventory was not generated.' }
    $metadata = ($raw -join "`n") | ConvertFrom-Json
    # Do not export absolute local paths, usernames, environment or config secrets.
    $packages = @($metadata.packages | Sort-Object name, version | ForEach-Object {
        [ordered]@{
            name = $_.name
            version = $_.version
            license = $_.license
            has_license_file = [bool]$_.license_file
            workspace_package = $_.id -in $metadata.workspace_members
        }
    })
    $destination = [System.IO.Path]::GetFullPath($OutputPath)
    $parent = Split-Path -Parent $destination
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
    $inventory = [ordered]@{
        description = 'Cargo dependency license inventory; not a full SBOM or legal approval'
        packages = $packages
    }
    [System.IO.File]::WriteAllText($destination, ($inventory | ConvertTo-Json -Depth 6), (New-Object System.Text.UTF8Encoding($false)))
    $unknown = @($packages | Where-Object { !$_.workspace_package -and !$_.license })
    Write-Output "Inventory written: $($packages.Count) packages; $($unknown.Count) external packages without an SPDX license expression."
} finally {
    Pop-Location
}
