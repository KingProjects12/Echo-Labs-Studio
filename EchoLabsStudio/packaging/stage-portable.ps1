param(
  [Parameter(Mandatory=$true)][string]$RuntimeDir,
  [string]$EditorExe = 'out/release/Echo Labs Studio.exe',
  [string]$WorkerExe = 'out/vulkan/EchoSpeech.exe',
  [string]$Destination,
  [string]$PythonExe
)
# Legacy manual staging; build-native.py is the preferred one-command workflow.
# Reuse its tested inventory and standard-library SHA-256 without Get-FileHash.
$ErrorActionPreference = 'Stop'
$src = Split-Path -Parent $PSScriptRoot
$version = (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'build-version.txt') -Raw).Trim()
if (-not $Destination) {
  $parent = Split-Path -Parent (Split-Path -Parent $src)
  $Destination = Join-Path $parent "Echo Labs Studio Build $version\portable"
}
if (-not $PythonExe) {
  if (Test-Path -LiteralPath 'C:\Python313\python.exe' -PathType Leaf) {
    $PythonExe = 'C:\Python313\python.exe'
  } else {
    $PythonExe = (Get-Command python.exe -CommandType Application -ErrorAction Stop).Source
  }
}
$helper = Join-Path $PSScriptRoot 'build-native.py'
$arguments = @('-B', $helper, '--stage-existing', '--runtime-dir', $RuntimeDir,
               '--editor-exe', $EditorExe, '--worker-exe', $WorkerExe, '--stage', $Destination)
# No stderr redirection/pipeline: PowerShell 5.1 must not convert a warning
# written to stderr by a native program into a terminating error.
& $PythonExe @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
