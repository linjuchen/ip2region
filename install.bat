@echo off
setlocal
set "START_DIR=%CD%"
cd /d "%~dp0"
set "SRC_DIR=%CD%"

set "REPO=linjuchen/ip2region"
if "%IP2REGION_RELEASE_TAG%"=="" set "IP2REGION_RELEASE_TAG=v1.1.0"
set "RELEASE_BASE=https://github.com/%REPO%/releases/download/%IP2REGION_RELEASE_TAG%"

where php >nul 2>nul || (echo ERROR: php not found in PATH & exit /b 1)

if not exist Makefile (
  where phpize.bat >nul 2>nul || (echo ERROR: phpize.bat not found & exit /b 1)
  call phpize.bat || exit /b 1
  call configure.js || exit /b 1
)

nmake /nologo /f Makefile || exit /b 1

for /f "delims=" %%D in ('php -r "echo realpath(ini_get('extension_dir'));"') do set "EXT_DIR=%%D"
echo extension_dir = %EXT_DIR%
copy /Y "x64\Release_TS\php_ip2region.dll" "%EXT_DIR%\" >nul || exit /b 1

if not exist "%START_DIR%\data" mkdir "%START_DIR%\data"
for %%N in (ip2region_v4.xdb ip2region_v6.xdb) do (
  if exist "%START_DIR%\data\%%N" (
    echo Using existing %START_DIR%\data\%%N
  ) else if defined IP2REGION_DATA_DIR if exist "%IP2REGION_DATA_DIR%\%%N" (
    copy /Y "%IP2REGION_DATA_DIR%\%%N" "%START_DIR%\data\" >nul
  ) else if exist "%SRC_DIR%\data\%%N" (
    copy /Y "%SRC_DIR%\data\%%N" "%START_DIR%\data\" >nul
  ) else (
    echo Downloading %RELEASE_BASE%/%%N
    powershell -NoProfile -Command "Invoke-WebRequest -Uri '%RELEASE_BASE%/%%N' -OutFile '%START_DIR%\data\%%N'" || exit /b 1
  )
)
echo XDB data directory = %START_DIR%\data

for /f "delims=" %%I in ('php -r "echo php_ini_loaded_file();"') do set "INI_FILE=%%I"
if defined INI_FILE (
  findstr /i /c:"extension=php_ip2region.dll" "%INI_FILE%" >nul
  if errorlevel 1 (
    >>"%INI_FILE%" echo extension=php_ip2region.dll
    echo Enabled extension=php_ip2region.dll in %INI_FILE%
  )
)

cd /d "%START_DIR%"
echo --- verification (from %START_DIR%) ---
php -r "echo extension_loaded('ip2region') ? (new Ip2Region())->simple('61.142.118.231') . PHP_EOL : 'NOT LOADED YET' . PHP_EOL;"
endlocal
