param(
    [string]$Workspace = "$env:SystemDrive\IceCreamDeps",
    [string]$VcpkgRoot = "",
    [string]$InstallRoot = "",
    [switch]$Build,
    [switch]$NoOpen
)

$ErrorActionPreference = 'Stop'

function Invoke-Checked {
    param([string]$File, [string[]]$Arguments)

    & $File @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Ошибка выполнения $File (код $LASTEXITCODE)."
    }
}

$project = $PSScriptRoot
$solution = Join-Path $project 'IceCream.sln'
$manifest = Join-Path $project 'vcpkg.json'

if (!(Test-Path -LiteralPath $solution) -or !(Test-Path -LiteralPath $manifest)) {
    throw 'Поместите setup.ps1 в корневой каталог IceCreamCPP.'
}

$git = Get-Command git.exe -ErrorAction SilentlyContinue
if (!$git) {
    throw 'Не установлен Git или он отсутствует в PATH.'
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswhere)) {
    throw 'Не найдена Visual Studio. Установите разработку классических приложений на C++.'
}

$vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or !$vs) {
    throw 'Не найдена Visual Studio с инструментами сборки C++ x64.'
}
$msbuild = Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe'
$devenv = Join-Path $vs 'Common7\IDE\devenv.exe'

if ($Build -and !(Test-Path -LiteralPath $msbuild)) {
    throw 'Не найден MSBuild.exe.'
}
if (!$NoOpen -and !(Test-Path -LiteralPath $devenv)) {
    throw 'Не найден devenv.exe.'
}

if (!$VcpkgRoot) {
    $VcpkgRoot = Join-Path $Workspace 'vcpkg'
}
if (!$InstallRoot) {
    $InstallRoot = Join-Path $Workspace 'installed'
}

$Workspace = [IO.Path]::GetFullPath($Workspace)
$VcpkgRoot = [IO.Path]::GetFullPath($VcpkgRoot)
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$buildtrees = Join-Path $Workspace 'buildtrees'
$packages = Join-Path $Workspace 'packages'
$downloads = Join-Path $Workspace 'downloads'
$temp = Join-Path $Workspace 'temp'

foreach ($path in @($Workspace, $VcpkgRoot, $InstallRoot)) {
    if ($path -match '[^\x21-\x7E]') {
        throw "Для vcpkg используйте путь без пробелов и кириллицы: $path"
    }
}

foreach ($path in @($Workspace, $buildtrees, $packages, $downloads, $temp)) {
    New-Item -ItemType Directory -Path $path -Force | Out-Null
}

$oldTemp = $env:TEMP
$oldTmp = $env:TMP
$oldRoot = $env:VCPKG_ROOT
$env:TEMP = $temp
$env:TMP = $temp
$env:VCPKG_ROOT = $VcpkgRoot

Push-Location $project
try {
    Write-Host '[1/4] Подготовка vcpkg'
    $bootstrap = Join-Path $VcpkgRoot 'bootstrap-vcpkg.bat'
    $vcpkg = Join-Path $VcpkgRoot 'vcpkg.exe'

    if (!(Test-Path -LiteralPath $bootstrap) -and !(Test-Path -LiteralPath $vcpkg)) {
        if (Test-Path -LiteralPath $VcpkgRoot) {
            throw "Каталог $VcpkgRoot уже существует, но не содержит vcpkg. Укажите другой -VcpkgRoot."
        }
        Invoke-Checked $git.Source @('clone', 'https://github.com/microsoft/vcpkg.git', $VcpkgRoot)
    }

    if (!(Test-Path -LiteralPath $vcpkg)) {
        Invoke-Checked $bootstrap @('-disableMetrics')
    }

    Write-Host '[2/4] Установка зависимостей'
    Invoke-Checked $vcpkg @(
        'install',
        '--triplet=x64-windows',
        "--x-install-root=$InstallRoot",
        "--x-buildtrees-root=$buildtrees",
        "--x-packages-root=$packages",
        "--downloads-root=$downloads"
    )

    $lib = Join-Path $InstallRoot 'x64-windows\lib'
    $debugLib = Join-Path $InstallRoot 'x64-windows\debug\lib'
    if (!(Get-ChildItem -LiteralPath $lib -Filter '*symengine*.lib' -ErrorAction SilentlyContinue) -or
        !(Get-ChildItem -LiteralPath $debugLib -Filter '*symengine*.lib' -ErrorAction SilentlyContinue)) {
        throw 'Не найдены библиотеки SymEngine для Release и Debug.'
    }

    Write-Host '[3/4] Настройка Visual Studio'
    Invoke-Checked $vcpkg @('integrate', 'install')

    $installedDir = $InstallRoot.TrimEnd('\') + '\'
    [Environment]::SetEnvironmentVariable('ICECREAM_VCPKG_DIR', $installedDir, 'User')
    $env:ICECREAM_VCPKG_DIR = $installedDir

    Write-Host '[4/4] Подготовка решения'
    if ($Build) {
        Invoke-Checked $msbuild @($solution, '/m', '/t:Build', '/p:Configuration=Release', '/p:Platform=x64')
    }

    if (!$NoOpen) {
        Start-Process -FilePath $devenv -ArgumentList ('"{0}"' -f $solution)
    }
    Write-Host 'Готово.' -ForegroundColor Green
}
finally {
    Pop-Location
    $env:TEMP = $oldTemp
    $env:TMP = $oldTmp
    $env:VCPKG_ROOT = $oldRoot
}
