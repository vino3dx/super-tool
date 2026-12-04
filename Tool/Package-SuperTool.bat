@echo off
setlocal

powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Package-SuperTool.ps1" %*
if errorlevel 1 (
    echo.
    echo 打包失败。
    exit /b %errorlevel%
)

echo.
echo 打包完成，文件位于: "%~dp0Packages"
endlocal
