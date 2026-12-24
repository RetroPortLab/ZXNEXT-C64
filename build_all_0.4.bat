@echo off
setlocal enabledelayedexpansion
rem NEXTC64 (KS3): builds the core in a fresh Vivado, then copies the
rem bitstream to any Next SD card it finds (TBBLUE.FW or \machines), into
rem \machines\nextc64 (made if missing, with its core.cfg and core.nxi), and
rem makes \c64 with its folders (system for the ROMs, programs, disks, carts, tapes).  If
rem local_sd\c64 is there (your own ROMs: never in a release or on GitHub),
rem what the card hasn't got of it is copied too.
rem The version is in VERSION (one line); this file is named for it
rem (build_all_0.4.bat now) and is renamed with every one.
rem It also makes the release: release\ZXNEXT-C64 v<version>\ (the files
rem as they go on the SD card) and release\ZXNEXT-C64 v<version>.zip.
rem Vivado's output goes to vivado\build\vivado.log too.
rem If the build fails, vivado\build\utilization_synth_hier.rpt says how
rem big each part came out (it is written before placing).
rem Made by Claude for Tyke's Retro Port Lab builds.
cd /d "%~dp0vivado"

rem ---- find Vivado (PATH first, then the usual install folders)
set VIV=
where vivado.bat >nul 2>&1 && set VIV=vivado
if not defined VIV for /d %%D in (D:\AMDDesignTools\* C:\AMDDesignTools\* E:\AMDDesignTools\* C:\Xilinx\Vivado\* D:\Xilinx\Vivado\* C:\Xilinx\* D:\Xilinx\*) do (
	if exist "%%D\Vivado\bin\vivado.bat" set "VIV=%%D\Vivado\bin\vivado.bat"
	if exist "%%D\bin\vivado.bat" set "VIV=%%D\bin\vivado.bat"
)
if not defined VIV (
	echo Vivado not found. Run this from a Vivado command prompt, or add its bin folder to PATH.
	pause & exit /b 1
)
echo Vivado: !VIV!

rem ---- the release name, from VERSION
set VER=
set /p VER=<..\VERSION
if not defined VER ( echo No VERSION file in the core's folder. & pause & exit /b 1 )
set "VER=!VER: =!"
set "REL=ZXNEXT-C64 v!VER!"
rem (0.8) the Next cores' shared corever tools (not in this repository)
set "CVDIR=%~dp0..\..\tools_misc\corever"
echo Release: !REL!
set FAILED=

echo.
echo ===== C64 =====
if not exist "build\" mkdir "build"
if exist "build\nextc64.bit" del "build\nextc64.bit"
call "!VIV!" -mode batch -nojournal -log build\vivado.log -source build.tcl
if not exist "build\nextc64.bit" ( echo *** C64 FAILED *** & set "FAILED=!FAILED! C64" )

rem ---- (0.8) corever (1.1) must read the version back from the .bit; if not,
rem the file goes nowhere.  (Without the shared tools, the check is skipped.)
if exist "build\nextc64.bit" (
	if exist "!CVDIR!\check_version.bat" (
		echo.
		set SHOWN=
		if exist "build\version.txt" set /p SHOWN=<"build\version.txt"
		call "!CVDIR!\check_version.bat" "build\nextc64.bit" "!SHOWN!"
		if errorlevel 1 (
			echo *** VERSION CHECK FAILED: nothing copied ***
			set "FAILED=!FAILED! version"
			move /y "build\nextc64.bit" "build\nextc64_badversion.bit" >nul
		)
	) else echo corever tools not found: the .bit's version is not checked
)

if exist "build\nextc64.bit" (
	echo.
	echo ===== release\!REL! =====
	if exist "..\release\!REL!\" rmdir /s /q "..\release\!REL!"
	if not exist "..\release\!REL!\machines\nextc64\" mkdir "..\release\!REL!\machines\nextc64"
	if not exist "..\release\!REL!\c64\" mkdir "..\release\!REL!\c64"
	copy /y "build\nextc64.bit" "..\release\!REL!\machines\nextc64\core3.bit" >nul
	copy /y "..\sdcard\machines\nextc64\core.cfg" "..\release\!REL!\machines\nextc64\" >nul
	if exist "..\sdcard\machines\nextc64\core.nxi" copy /y "..\sdcard\machines\nextc64\core.nxi" "..\release\!REL!\machines\nextc64\" >nul
	copy /y "..\sdcard\c64\readme.txt" "..\release\!REL!\c64\" >nul
	if not exist "..\release\!REL!\c64\system\" mkdir "..\release\!REL!\c64\system"
	copy /y "..\sdcard\c64\system\readme.txt" "..\release\!REL!\c64\system\" >nul
	for %%F in (programs disks carts tapes) do (
		if not exist "..\release\!REL!\c64\%%F\" mkdir "..\release\!REL!\c64\%%F"
		copy /y "..\sdcard\c64\%%F\readme.txt" "..\release\!REL!\c64\%%F\" >nul
	)
	copy /y "..\README.md" "..\release\!REL!\" >nul
	if exist "..\release\!REL!.zip" del "..\release\!REL!.zip"
	powershell -NoProfile -Command "Compress-Archive -Path '..\release\!REL!\*' -DestinationPath '..\release\!REL!.zip' -Force" && echo   release\!REL!.zip
	rem (the next build's VERSION must not be lower than this)
	>"..\release\last_version.txt" echo !VER!
)

echo.
echo ===== copying to SD cards =====
set FOUND=
rem (a Next card: TBBLUE.FW at its root, or a \machines folder)
for %%L in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
 set CARD=
 if exist "%%L:\TBBLUE.FW" set CARD=1
 if exist "%%L:\machines\" set CARD=1
 if "!CARD!"=="1" (
	set FOUND=1
	echo SD card on %%L:
	if exist "build\nextc64.bit" (
		if not exist "%%L:\machines\nextc64\" mkdir "%%L:\machines\nextc64"
		copy /y "build\nextc64.bit" "%%L:\machines\nextc64\core3.bit" >nul && echo   machines\nextc64\core3.bit
		copy /y "..\sdcard\machines\nextc64\core.cfg" "%%L:\machines\nextc64\" >nul
		if exist "..\sdcard\machines\nextc64\core.nxi" if not exist "%%L:\machines\nextc64\core.nxi" copy /y "..\sdcard\machines\nextc64\core.nxi" "%%L:\machines\nextc64\" >nul
		if not exist "%%L:\c64\" mkdir "%%L:\c64"
		if not exist "%%L:\c64\readme.txt" copy /y "..\sdcard\c64\readme.txt" "%%L:\c64\" >nul
		if not exist "%%L:\c64\system\" mkdir "%%L:\c64\system"
		if not exist "%%L:\c64\system\readme.txt" copy /y "..\sdcard\c64\system\readme.txt" "%%L:\c64\system\" >nul
		for %%F in (programs disks carts tapes) do (
			if not exist "%%L:\c64\%%F\" mkdir "%%L:\c64\%%F"
			if not exist "%%L:\c64\%%F\readme.txt" copy /y "..\sdcard\c64\%%F\readme.txt" "%%L:\c64\%%F\" >nul
		)
		if exist "..\local_sd\c64\" robocopy "..\local_sd\c64" "%%L:\c64" /E /XC /XN /XO /NFL /NDL /NJH /NJS >nul
	)
) )
if not defined FOUND echo No Next SD card found: copy vivado\build\nextc64.bit to \machines\nextc64\core3.bit by hand.
echo.
if defined FAILED ( echo FAILED:!FAILED!  -- tell Claude, and send vivado\build\ reports if asked ) else echo Build OK: !REL!
pause
