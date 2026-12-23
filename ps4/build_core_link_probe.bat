@echo off
setlocal EnableExtensions
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
if not defined OO_PS4_TOOLCHAIN set "OO_PS4_TOOLCHAIN=%USERPROFILE%\Documents\PS4DevKitETC\OpenOrbis\PS4Toolchain"
set "LLVM=C:\Program Files\LLVM\bin"
set "OUT=%~dp0out\core"
set "BIG_OUT=%OUT%\big_archive"
if not exist "%OUT%\libskate3_core.a" (
  echo Missing libskate3_core.a. Run build_core.bat first.
  exit /b 2
)
if not exist "%BIG_OUT%" mkdir "%BIG_OUT%"
"%LLVM%\clang++.exe" --target=x86_64-pc-freebsd12-elf -std=c++20 -D_GNU_SOURCE -fPIC -funwind-tables -fno-fast-math -ffp-contract=off -isysroot "%OO_PS4_TOOLCHAIN%" -isystem "%OO_PS4_TOOLCHAIN%\include" -isystem "%OO_PS4_TOOLCHAIN%\include\c++\v1" -I"%ROOT%\assets\include" -I"%ROOT%\platform\include" -c "%ROOT%\assets\src\zlib_inflate.cpp" -o "%BIG_OUT%\zlib_inflate.o"
if errorlevel 1 exit /b 1
"%LLVM%\clang++.exe" --target=x86_64-pc-freebsd12-elf -std=c++20 -D_GNU_SOURCE -fPIC -funwind-tables -fno-fast-math -ffp-contract=off -isysroot "%OO_PS4_TOOLCHAIN%" -isystem "%OO_PS4_TOOLCHAIN%\include" -isystem "%OO_PS4_TOOLCHAIN%\include\c++\v1" -I"%ROOT%\assets\include" -I"%ROOT%\platform\include" -c "%ROOT%\assets\src\big_archive.cpp" -o "%BIG_OUT%\big_archive.o"
if errorlevel 1 exit /b 1
"%LLVM%\clang++.exe" --target=x86_64-pc-freebsd12-elf -std=c++20 -D_GNU_SOURCE -DSKATE3_SINGLE_THREADED_ASSETS=1 -fPIC -funwind-tables -fno-fast-math -ffp-contract=off -isysroot "%OO_PS4_TOOLCHAIN%" -isystem "%OO_PS4_TOOLCHAIN%\include" -isystem "%OO_PS4_TOOLCHAIN%\include\c++\v1" -I"%ROOT%\assets\include" -I"%ROOT%\platform\include" -I"%ROOT%\include" -c "%ROOT%\assets\src\rx2_world.cpp" -o "%BIG_OUT%\rx2_world.o"
if errorlevel 1 exit /b 1
"%LLVM%\llvm-ar.exe" rcs "%OUT%\libskate3_big_archive.a" "%BIG_OUT%\zlib_inflate.o" "%BIG_OUT%\big_archive.o" "%BIG_OUT%\rx2_world.o"
if errorlevel 1 exit /b 1
"%LLVM%\clang++.exe" --target=x86_64-pc-freebsd12-elf -std=c++20 -D_GNU_SOURCE -fPIC -funwind-tables -fno-fast-math -ffp-contract=off -isysroot "%OO_PS4_TOOLCHAIN%" -isystem "%OO_PS4_TOOLCHAIN%\include" -isystem "%OO_PS4_TOOLCHAIN%\include\c++\v1" -I"%ROOT%\include" -I"%ROOT%\platform\include" -I"%ROOT%\assets\include" -c "%~dp0core_link_probe.cpp" -o "%OUT%\core_link_probe.o"
if errorlevel 1 exit /b 1
"%LLVM%\ld.lld.exe" -m elf_x86_64 -pie --script "%OO_PS4_TOOLCHAIN%\link.x" --eh-frame-hdr -L"%OO_PS4_TOOLCHAIN%\lib" "%OO_PS4_TOOLCHAIN%\lib\crt1.o" "%OUT%\core_link_probe.o" --whole-archive "%OUT%\libskate3_core.a" "%OUT%\libskate3_big_archive.a" --no-whole-archive -lc -lkernel -lc++ -o "%OUT%\core_link_probe.elf"
if errorlevel 1 exit /b 1
"%LLVM%\llvm-readobj.exe" --file-headers --program-headers --dynamic-table "%OUT%\core_link_probe.elf"
if errorlevel 1 exit /b 1
echo Built: %OUT%\core_link_probe.elf
exit /b 0
