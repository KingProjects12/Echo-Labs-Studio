param(
  [Parameter(Mandatory=$true)][string]$RuntimeDir,
  [string]$EditorExe = 'out/release/Echo Labs Studio.exe',
  [string]$WorkerExe = 'out/vulkan/EchoSpeech.exe',
  [string]$Destination = 'out/portable/Echo Labs Studio 0.9.4'
)
$ErrorActionPreference = 'Stop'
$src = Split-Path -Parent $PSScriptRoot
$runtime = (Resolve-Path -LiteralPath $RuntimeDir).Path
$editor = (Resolve-Path -LiteralPath $EditorExe).Path
$worker = (Resolve-Path -LiteralPath $WorkerExe).Path
$dest = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $dest) { throw 'Choose a new, empty destination; existing installations are preserved.' }
$hashes = @{}
Get-Content -LiteralPath (Join-Path $PSScriptRoot 'accepted-runtime.sha256') | ForEach-Object {
  if ($_ -match '^([0-9a-f]{64})  (.+)$') { $hashes[$Matches[2]] = $Matches[1] }
}
$files = @(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'runtime.txt') | Where-Object { $_ -and $_ -ne 'EchoSpeech.exe' -and $_ -ne 'Echo Labs Studio.exe' })
# Verify every dependency before touching the destination. Never copy either old executable.
foreach ($f in $files) {
  $local = Join-Path $runtime $f
  if (-not (Test-Path -LiteralPath $local -PathType Leaf) -or -not $hashes.ContainsKey($f)) { throw "Reference dependency missing: $f" }
  $actual = (Get-FileHash -LiteralPath $local -Algorithm SHA256).Hash.ToLowerInvariant()
  if ($actual -ne $hashes[$f]) { throw "Reference dependency changed: $f" }
}
New-Item -ItemType Directory -Path $dest | Out-Null
foreach ($f in $files) {
  $target = Join-Path $dest $f
  New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
  Copy-Item -LiteralPath (Join-Path $runtime $f) -Destination $target
}
Copy-Item -LiteralPath $editor -Destination (Join-Path $dest 'Echo Labs Studio.exe')
Copy-Item -LiteralPath $worker -Destination (Join-Path $dest 'EchoSpeech.exe')
Copy-Item -LiteralPath (Join-Path $src 'README.txt') -Destination $dest
Copy-Item -LiteralPath (Join-Path $src 'licenses') -Destination $dest -Recurse
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'build-version.txt') -Destination $dest
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'runtime.txt') -Destination $dest
Write-Host "Staged rebuilt editor and worker at $dest; original reference directory untouched."
