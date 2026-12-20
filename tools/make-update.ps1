<#
.SYNOPSIS  Packs a folder into losa-update-<version>.tar - upload it as an asset of a GitHub Release of Lap24/LosaOS.
.EXAMPLE   .\tools\make-update.ps1 -Version 0.2.0 -Source .\update-files
  The folder mirrors the Losa OS file system: update-files\etc\packages.idk, update-files\apps\foo.las, ...
  Existing files are replaced, new files are added, when a user installs the update.
#>
param([Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][string]$Source, [string]$OutDir = (Join-Path $PSScriptRoot '..\dist'))
$ErrorActionPreference = 'Stop'
Add-Type -Path (Join-Path $PSScriptRoot 'LosaIso.cs')
$src = (Resolve-Path $Source).Path
$files = New-Object 'System.Collections.Generic.List[Losa.BuildFile]'
Get-ChildItem $src -Recurse -File | ForEach-Object {
    $rel = $_.FullName.Substring($src.Length).TrimStart('\','/').Replace('\','/')
    $files.Add([Losa.BuildFile]::new($rel, [IO.File]::ReadAllBytes($_.FullName)))
}
New-Item -ItemType Directory -Force $OutDir | Out-Null
$out = Join-Path $OutDir "losa-update-$Version.tar"
[IO.File]::WriteAllBytes($out, [Losa.TarWriter]::Build($files))
Write-Host "Wrote $out ($($files.Count) files). Attach it to a GitHub Release of Lap24/LosaOS."
