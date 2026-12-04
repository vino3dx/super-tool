[CmdletBinding()]
param(
    [string]$PluginDirectory,
    [string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'

$scriptRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
if ([string]::IsNullOrWhiteSpace($PluginDirectory)) {
    $PluginDirectory = Join-Path $scriptRoot '..\Plugins\SuperTool'
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $scriptRoot 'Packages'
}

$PluginDirectory = [System.IO.Path]::GetFullPath($PluginDirectory)
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
$PluginFile = Join-Path $PluginDirectory 'SuperTool.uplugin'

if (-not (Test-Path -LiteralPath $PluginFile -PathType Leaf)) {
    throw "找不到插件文件: $PluginFile"
}

$sourceItems = @(
    'SuperTool.uplugin',
    'Source',
    'Resources',
    'Config'
)

foreach ($item in $sourceItems) {
    $itemPath = Join-Path $PluginDirectory $item
    if (-not (Test-Path -LiteralPath $itemPath)) {
        Write-Warning "插件中不存在，已跳过: $item"
    }
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

$stagingRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("SuperTool-Packaging-" + [guid]::NewGuid().ToString('N'))
$stagingPlugin = Join-Path $stagingRoot 'SuperTool'

try {
    New-Item -ItemType Directory -Force -Path $stagingPlugin | Out-Null

    foreach ($item in $sourceItems) {
        $sourcePath = Join-Path $PluginDirectory $item
        if (Test-Path -LiteralPath $sourcePath) {
            Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $stagingPlugin $item) -Recurse -Force
        }
    }

    $versions = 0..9 | ForEach-Object { "5.$_" }
    foreach ($version in $versions) {
        $zipPath = Join-Path $OutputDirectory ("SuperTool-UE$version.zip")
        if (Test-Path -LiteralPath $zipPath) {
            Remove-Item -LiteralPath $zipPath -Force
        }

        Compress-Archive -LiteralPath $stagingPlugin -DestinationPath $zipPath -CompressionLevel Optimal
        Write-Host "已生成: $zipPath"
    }

    Write-Host "完成：已生成 $($versions.Count) 个源码包。"
    Write-Host "已排除: Binaries、Intermediate，以及插件目录中的其他构建缓存。"
}
finally {
    if (Test-Path -LiteralPath $stagingRoot) {
        Remove-Item -LiteralPath $stagingRoot -Recurse -Force
    }
}
