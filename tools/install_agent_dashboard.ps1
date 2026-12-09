# 安装本地 Windows 管理窗口和快捷方式。 / Install the local Windows dashboard and desktop shortcut.
param([string]$Python = "", [switch]$NoLaunch)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$appDir = Join-Path $env:LOCALAPPDATA "PicoNano\AI Dashboard"
$venv = Join-Path $appDir "venv"
$pythonExe = Join-Path $venv "Scripts\python.exe"
$windowExe = Join-Path $venv "Scripts\pythonw.exe"
$gui = Join-Path $PSScriptRoot "agent_workbench_gui.pyw"
New-Item -ItemType Directory -Force -Path $appDir | Out-Null
if (!(Test-Path -LiteralPath $pythonExe)) {
    if ($Python) { & $Python -m venv $venv }
    else { & py -3 -m venv $venv }
    if ($LASTEXITCODE) { throw "Python virtual environment setup failed" }
}
& $pythonExe -m pip install "pyserial==3.5" "pystray==0.19.5" "Pillow>=11,<14" "zstandard>=0.23,<1"
if ($LASTEXITCODE) { throw "Dashboard dependency installation failed" }
$icon = Join-Path $appDir "dashboard.ico"
& $pythonExe $gui --write-icon $icon
if ($LASTEXITCODE) { throw "Dashboard icon could not be generated" }
$desktop = [Environment]::GetFolderPath("DesktopDirectory")
$name = "Reveriex AI" + [char]0x770B + [char]0x677F
$shortcutPath = Join-Path $desktop ($name + ".lnk")
$link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcutPath)
$link.TargetPath = $windowExe
$link.Arguments = '"' + $gui + '"'
$link.WorkingDirectory = $root
$link.IconLocation = $icon
$link.Save()
Write-Output $shortcutPath
if (!$NoLaunch) { Start-Process -FilePath $shortcutPath }
