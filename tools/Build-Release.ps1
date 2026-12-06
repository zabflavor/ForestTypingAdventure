# Run in PowerShell on a Windows development machine with VS 2022 and EasyX.
[CmdletBinding()]
param(
    [string] $OutputDirectory = (Join-Path ([IO.Path]::GetTempPath()) 'ForestTypingAdventure-Releases')
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$command = Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if ($command) {
    $msbuild = $command.Source
} else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path -LiteralPath $vswhere)) { throw 'Install Visual Studio 2022 with Desktop development with C++.' }
    $msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' |
        Select-Object -First 1
    if (!$msbuild) { throw 'MSBuild.exe not found.' }
}

$build = Join-Path ([IO.Path]::GetTempPath()) ('forest-build-' + [guid]::NewGuid().ToString('N'))
$package = Join-Path $build 'ForestTypingAdventure'
try {
    New-Item -ItemType Directory -Path $package | Out-Null
    & $msbuild (Join-Path $root 'ForestTypingAdventure.sln') /t:Build /m /nologo /p:Configuration=Release /p:Platform=x64 "/p:OutDir=$build\bin/" "/p:IntDir=$build\obj/"
    if ($LASTEXITCODE -ne 0) { throw 'Release build failed. Verify the v143 toolset and x64 EasyX installation.' }
    Copy-Item -LiteralPath (Join-Path $build 'bin\ForestTypingAdventure.exe') -Destination $package
    Copy-Item -LiteralPath (Join-Path $root 'ForestTypingAdventure\assets') -Destination $package -Recurse
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
    $archive = Join-Path $OutputDirectory ('ForestTypingAdventure-Windows-x64-' + (Get-Date -Format 'yyyyMMdd-HHmmssfff') + '.zip')
    Compress-Archive -LiteralPath $package -DestinationPath $archive
    Write-Output $archive
} finally {
    if (Test-Path -LiteralPath $build) { Remove-Item -LiteralPath $build -Recurse -Force }
}
