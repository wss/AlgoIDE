# 将 spdlog / GoogleTest 克隆到 third_party/（浅克隆固定标签）。
# 用法（仓库根目录）: pwsh -File third_party/fetch-deps.ps1
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path (Join-Path $Root "CMakeLists.txt"))) {
  $Root = $PSScriptRoot + "\.."
}
Set-Location $Root

function Ensure-Clone([string]$Url, [string]$Branch, [string]$Dest) {
  if (Test-Path (Join-Path $Dest "CMakeLists.txt")) {
    Write-Host "skip (exists): $Dest"
    return
  }
  if (Test-Path $Dest) { Remove-Item -Recurse -Force $Dest }
  Write-Host "clone $Url @ $Branch -> $Dest"
  git clone --depth 1 --branch $Branch $Url $Dest
}

Ensure-Clone "https://github.com/gabime/spdlog.git" "v1.15.3" "third_party/spdlog"
Ensure-Clone "https://github.com/google/googletest.git" "v1.16.0" "third_party/googletest"
Write-Host "done."
