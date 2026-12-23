@echo off
setlocal EnableExtensions EnableDelayedExpansion
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "LLVM=C:\Program Files\LLVM\bin"
set "TOOLCHAIN=%USERPROFILE%\Documents\PS4DevKitETC\OpenOrbis\PS4Toolchain"
set "OUT=%~dp0out\core"
if not exist "%LLVM%\clang++.exe" exit /b 2
if not exist "%LLVM%\llvm-ar.exe" exit /b 2
if not exist "%TOOLCHAIN%\include\c++\v1" exit /b 2
if not exist "%ROOT%\build\game\generated\tu3" (
  echo Missing generated TU3 code. Run SETUP.cmd first.
  exit /b 2
)
if not exist "%OUT%" mkdir "%OUT%"
set "SOURCES=src/collision_asset.cpp src/collision_world.cpp src/park_collision.cpp src/native_body.cpp src/physics_snapshot.cpp src/reference_vmx_math.cpp src/rotation_probe.cpp src/vmx_reference_fast.cpp src/body_update.cpp src/scoring.cpp src/contact_solver.cpp src/contact_snapshot.cpp src/contact_builder.cpp src/contact_build_snapshot.cpp src/triangle_feature.cpp src/world_query.cpp src/world_kernels.cpp src/world_contacts.cpp src/joint_solver.cpp src/gesture.cpp src/animation_clip.cpp src/ollie_graph.cpp src/skater_profile.cpp src/skater_body.cpp src/board_records.cpp src/animation_pose.cpp src/camera_rig.cpp src/camera_sweep.cpp src/joint_builder.cpp src/ground_jump.cpp src/hook_drive.cpp src/drive_builder.cpp src/skater_spawn.cpp src/skater_joints.cpp src/skater_record.cpp src/skater_drives.cpp src/skater_assembly.cpp src/deck_lab.cpp"
set "FLAGS=--target=x86_64-pc-freebsd12-elf -std=c++20 -D_GNU_SOURCE -DSKATE3_HAS_JOINT_BUILDER=1 -DSKATE3_HAS_GROUND_JUMP=1 -DSKATE3_HAS_HOOK_DRIVE=1 -DSKATE3_HAS_DRIVE_BUILDER=1 -DSKATE3_HAS_SKATER_SPAWN=1 -DSKATE3_HAS_SKATER_DRIVES=1 -fPIC -funwind-tables -fno-fast-math -ffp-contract=off -isysroot %TOOLCHAIN% -isystem %TOOLCHAIN%\include -isystem %TOOLCHAIN%\include\c++\v1 -I%ROOT%\include -I%ROOT%\platform\include -I%ROOT%\src -I%ROOT%\build\game\generated\tu3"
if exist "%OUT%\libskate3_core.a" del "%OUT%\libskate3_core.a"
for %%S in (%SOURCES%) do (
  echo [PS4] compiling %%S
  "%LLVM%\clang++.exe" %FLAGS% -c "%ROOT%\%%S" -o "%OUT%\%%~nS.o"
  if errorlevel 1 exit /b 1
)
>"%OUT%\core.rsp" (
  for %%S in (%SOURCES%) do echo "%OUT%\%%~nS.o"
)
"%LLVM%\llvm-ar.exe" rcs "%OUT%\libskate3_core.a" @"%OUT%\core.rsp"
if errorlevel 1 exit /b 1
"%LLVM%\llvm-ar.exe" t "%OUT%\libskate3_core.a"
if errorlevel 1 exit /b 1
exit /b 0
