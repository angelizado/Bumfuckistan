@echo off
setlocal EnableExtensions
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
if not defined OO_PS4_TOOLCHAIN set "OO_PS4_TOOLCHAIN=%USERPROFILE%\Documents\PS4DevKitETC\OpenOrbis\PS4Toolchain"
set "OUT=%~dp0out\core_pkg"
set "CORE=%~dp0out\core"
set "PKGTOOL=%OO_PS4_TOOLCHAIN%\bin\windows\PkgTool.Core.exe"
set "FSELF=%OO_PS4_TOOLCHAIN%\bin\windows\create-fself.exe"
set "CREATEGP4=%OO_PS4_TOOLCHAIN%\bin\windows\create-gp4.exe"
set "SAMPLE=%OO_PS4_TOOLCHAIN%\samples\hello_world"
if not exist "%CORE%\core_link_probe.elf" (
  echo Missing core_link_probe.elf. Run build_core_link_probe.bat first.
  exit /b 2
)
if not exist "%OUT%\sce_sys\about" mkdir "%OUT%\sce_sys\about"
if not exist "%OUT%\sce_module" mkdir "%OUT%\sce_module"
copy /y "%SAMPLE%\sce_sys\icon0.png" "%OUT%\sce_sys\icon0.png" >nul
copy /y "%SAMPLE%\sce_sys\about\right.sprx" "%OUT%\sce_sys\about\right.sprx" >nul
copy /y "%SAMPLE%\sce_module\libc.prx" "%OUT%\sce_module\libc.prx" >nul
copy /y "%SAMPLE%\sce_module\libSceFios2.prx" "%OUT%\sce_module\libSceFios2.prx" >nul
if errorlevel 1 exit /b 1
pushd "%OUT%"
"%FSELF%" -in "%CORE%\core_link_probe.elf" --out "%OUT%\core_link_probe.oelf" --eboot "eboot.bin" --paid 0x3800000000000011
if errorlevel 1 (
  popd
  exit /b 1
)
popd
if not exist "%OUT%\eboot.bin" exit /b 1
"%PKGTOOL%" sfo_new "%OUT%\sce_sys\param.sfo"
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" APP_TYPE --type Integer --maxsize 4 --value 1
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" APP_VER --type Utf8 --maxsize 8 --value 0.3.0
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" ATTRIBUTE --type Integer --maxsize 4 --value 0
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" CATEGORY --type Utf8 --maxsize 4 --value gd
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" CONTENT_ID --type Utf8 --maxsize 48 --value IV0000-BUMB00002_00-BUMFCORELINK0001
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" SYSTEM_VER --type Integer --maxsize 4 --value 0
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" TITLE --type Utf8 --maxsize 128 --value "Bumfuckistan PS4 Core Link Probe"
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" TITLE_ID --type Utf8 --maxsize 12 --value BUMB00002
if errorlevel 1 exit /b 1
"%PKGTOOL%" sfo_setentry "%OUT%\sce_sys\param.sfo" VERSION --type Utf8 --maxsize 8 --value 0.3.0
if errorlevel 1 exit /b 1
(
  echo ^<?xml version="1.0"?^>
  echo ^<psproject xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" fmt="gp4" version="1000"^>
  echo ^<volume^>^<volume_type^>pkg_ps4_app^</volume_type^>^<volume_id^>BUMB00002^</volume_id^>^<volume_ts^>2026-12-23 00:00:00^</volume_ts^>
  echo ^<package content_id="IV0000-BUMB00002_00-BUMFCORELINK0001" passcode="00000000000000000000000000000000" storage_type="digital50" app_type="full" /^>
  echo ^<chunk_info chunk_count="1" scenario_count="1"^>^<chunks^>^<chunk id="0" layer_no="0" label="Chunk #0" /^>^</chunks^>^<scenarios default_id="0"^>^<scenario id="0" type="sp" initial_chunk_count="1" label="Scenario #0"^>0^</scenario^>^</scenarios^>^</chunk_info^>^</volume^>
  echo ^<files img_no="0"^>
  echo ^<file targ_path="eboot.bin" orig_path="eboot.bin" /^>
  echo ^<file targ_path="sce_sys/about/right.sprx" orig_path="sce_sys/about/right.sprx" /^>
  echo ^<file targ_path="sce_sys/param.sfo" orig_path="sce_sys/param.sfo" /^>
  echo ^<file targ_path="sce_sys/icon0.png" orig_path="sce_sys/icon0.png" /^>
  echo ^<file targ_path="sce_module/libc.prx" orig_path="sce_module/libc.prx" /^>
  echo ^<file targ_path="sce_module/libSceFios2.prx" orig_path="sce_module/libSceFios2.prx" /^>^</files^>
  echo ^<rootdir^>^<dir targ_name="sce_sys"^>^<dir targ_name="about" /^>^</dir^>^<dir targ_name="sce_module" /^>^</rootdir^>^</psproject^>
) > "%OUT%\pkg.gp4"
if errorlevel 1 exit /b 1
pushd "%OUT%"
"%CREATEGP4%" -out pkg.gp4 --content-id=IV0000-BUMB00002_00-BUMFCORELINK0001 --files "eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx"
if errorlevel 1 (
  popd
  exit /b 1
)
"%PKGTOOL%" pkg_build pkg.gp4 .
if errorlevel 1 (
  popd
  exit /b 1
)
popd
"%PKGTOOL%" pkg_validate --verbose "%OUT%\IV0000-BUMB00002_00-BUMFCORELINK0001.pkg"
if errorlevel 1 exit /b 1
echo Built and validated diagnostic package: %OUT%\IV0000-BUMB00002_00-BUMFCORELINK0001.pkg
exit /b 0
