[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$Project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$BuildLog = Join-Path $Project 'build-latest.log'
$ErrorLog = Join-Path $Project 'build-error-latest.log'
function Log([string]$Message) {
    Write-Host $Message
    Add-Content -LiteralPath $BuildLog -Encoding UTF8 -Value $Message
}
function Run-Native([string]$Exe, [string[]]$Arguments) {
    Log ($Exe + ' ' + ($Arguments -join ' '))
    $saved = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        & $Exe @Arguments 2>&1 | ForEach-Object {
            $line = $_.ToString()
            Write-Host $line
            Add-Content -LiteralPath $BuildLog -Encoding UTF8 -Value $line
        }
        $rc = $LASTEXITCODE
    } finally { $ErrorActionPreference = $saved }
    if ($rc -ne 0) { throw "$Exe failed: $rc" }
}
try {
    Set-Content -LiteralPath $BuildLog -Encoding UTF8 -Value 'ACC Menu Companion 2.1.0 / 1.7.104'
    $Toolchain = $env:SKSE_TOOLCHAIN_ROOT
    if ([string]::IsNullOrWhiteSpace($Toolchain)) {
        $Toolchain = Join-Path $Project '..\_toolchain'
        if (!(Test-Path -LiteralPath $Toolchain -PathType Container)) {
            $Toolchain = Join-Path $env:USERPROFILE 'SkyrimBuild\_toolchain'
        }
    }
    $Toolchain = [IO.Path]::GetFullPath($Toolchain)
    $lib = Join-Path $Project 'lib\CommonLibSSE-NG'
    if (!(Test-Path -LiteralPath (Join-Path $lib 'xmake.lua') -PathType Leaf)) {
        $source = $env:ACC_COMMONLIB_ROOT
        if ([string]::IsNullOrWhiteSpace($source)) {
            $source = Join-Path $Toolchain 'CommonLibSSE-NG-v9.1.0'
            if (!(Test-Path (Join-Path $source 'xmake.lua'))) {
                $source = Join-Path $Toolchain 'CommonLibSSE-NG-1.7.104-ref'
            }
        }
        if (!(Test-Path (Join-Path $source 'xmake.lua'))) {
            throw '1.7.104 CommonLibSSE-NG missing. Set ACC_COMMONLIB_ROOT or place it in lib\CommonLibSSE-NG.'
        }
        Log ('Copying CommonLib to isolated project folder from ' + $source)
        New-Item -ItemType Directory -Path $lib -Force | Out-Null
        & robocopy.exe $source $lib /E /XD .git .xmake build /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw 'CommonLib copy failed.' }
    }
    $menu = Join-Path $Project 'lib\SKSE-Menu-Framework-3-API'
    if (!(Test-Path (Join-Path $menu 'SKSEMenuFramework.h'))) {
        $candidates = @($env:ACC_MENU_API_ROOT,$env:DRENCH_MENU_API_ROOT,
            (Join-Path $Toolchain 'SKSE-Menu-Framework-3-API'),
            (Join-Path $Project '..\TETHER-main\src\API\SKSEMenuFramework'),
            (Join-Path $Project '..\TETHER-1.7.104\src\API\SKSEMenuFramework'))
        $api = $null
        foreach ($candidate in $candidates) {
            if ($candidate -and (Test-Path (Join-Path $candidate 'SKSEMenuFramework.h'))) {
                $api = $candidate
                break
            }
        }
        if (!$api) {
            throw 'SKSE Menu Framework 3 API header missing. Set ACC_MENU_API_ROOT to its folder or place API files in lib\SKSE-Menu-Framework-3-API.'
        }
        New-Item -ItemType Directory -Path $menu -Force | Out-Null
        Copy-Item -Path (Join-Path $api '*') -Destination $menu -Recurse -Force
    }

    $menuHeader = Get-Content -LiteralPath (Join-Path $menu 'SKSEMenuFramework.h') -Raw
    foreach ($apiSymbol in @('AddSectionItem','SetSection','TextUnformatted','SeparatorText','InputInt','Checkbox')) {
        if (!$menuHeader.Contains($apiSymbol)) { throw "Menu Framework API missing: $apiSymbol" }
    }
    $xmake = (Get-Command xmake.exe -CommandType Application -ErrorAction Stop).Source
    Push-Location $Project
    try {
        Run-Native $xmake @('f','-c','-y','-p','windows','-a','x64','-m','releasedbg','--skyrim_se=n','--skyrim_ae=y','--skyrim_vr=n')
        Run-Native $xmake @('build','-y','ACCMenu')
    } finally { Pop-Location }
    $DLL = Join-Path $Project 'build\windows\x64\releasedbg\ACCMenu.dll'
    if (!(Test-Path $DLL -PathType Leaf)) { throw 'ACCMenu.dll was not produced.' }
    $dist = Join-Path $Project 'dist'
    $stage = Join-Path $dist 'dll-staging-v210'
    $plugins = Join-Path $stage 'SKSE\Plugins'
    New-Item -ItemType Directory -Path $plugins -Force | Out-Null
    Copy-Item -LiteralPath $DLL -Destination (Join-Path $plugins 'ACCMenu.dll') -Force
    $localeSource = Join-Path $Project 'localization\SKSE\Plugins\ACCMenu\Languages'
    if (!(Test-Path -LiteralPath (Join-Path $localeSource 'English.json'))) { throw 'Localization files missing.' }
    $localeDest = Join-Path $plugins 'ACCMenu\Languages'
    New-Item -ItemType Directory -Path $localeDest -Force | Out-Null
    Copy-Item -Path (Join-Path $localeSource '*.json') -Destination $localeDest -Force
    $pdb = Join-Path $Project 'build\windows\x64\releasedbg\ACCMenu.pdb'
    if (Test-Path $pdb -PathType Leaf) { Copy-Item -LiteralPath $pdb -Destination (Join-Path $plugins 'ACCMenu.pdb') -Force }
    $out = Join-Path $dist 'ACC-Menu-2.1.0-Skyrim-1.7.104-DLL.zip'
    Copy-Item -LiteralPath (Join-Path $Project 'LICENSE') -Destination (Join-Path $stage 'LICENSE.txt') -Force
    Copy-Item -LiteralPath (Join-Path $Project 'README.md') -Destination (Join-Path $stage 'README.txt') -Force
    Compress-Archive -Path @((Join-Path $stage 'SKSE'),(Join-Path $stage 'LICENSE.txt'),(Join-Path $stage 'README.txt')) -DestinationPath $out -Force
    Log ("BUILD SUCCESS: " + $out)
    if (Test-Path $ErrorLog) { Remove-Item -LiteralPath $ErrorLog -Force }
    exit 0
} catch {
    $message = $_.Exception.Message
    if (Test-Path $BuildLog) { Copy-Item -LiteralPath $BuildLog -Destination $ErrorLog -Force }
    Add-Content -LiteralPath $ErrorLog -Encoding UTF8 -Value ("BUILD ERROR: " + $message)
    Write-Host ("BUILD FAILED: " + $message)
    exit 1
}
