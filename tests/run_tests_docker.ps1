# Usage: ./tests/run_tests_docker.ps1 [-TargetArch amd64|arm64|armhf|i386|riscv64]
param(
    [ValidateSet('amd64', 'arm64', 'armhf', 'i386', 'riscv64')]
    [string]$TargetArch = 'amd64'
)
$ErrorActionPreference = 'Stop'
$RootDir = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Artifacts = Join-Path $RootDir 'artifacts'
$Image = "splix-builder:$TargetArch"

Get-Content -Raw (Join-Path $RootDir 'Dockerfile') |
    docker build --platform linux/amd64 --build-arg "DEB_ARCH=$TargetArch" -t $Image -
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

New-Item -ItemType Directory -Force -Path $Artifacts | Out-Null
docker run --rm --platform linux/amd64 -e SPLIX_ARTIFACTS=/output `
    -v "${RootDir}:/workspace:ro" -v "${Artifacts}:/output" `
    $Image bash tests/test_build.sh $TargetArch
exit $LASTEXITCODE
