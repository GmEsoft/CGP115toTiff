@echo off
call vcvars32.bat
if errorlevel 1 pause && exit /B %ERRORLEVEL%

cl /EHsc CGP115toTiff.cpp >CGP115toTiff.out
if errorlevel 1 echo Error(s) found ! && pause && exit /B %ERRORLEVEL%

CGP115toTiff -?
CGP115toTiff -? 2>HELP.TXT

set CMD=CGP115toTiff -o:test.tif -d  -w:1
echo %CMD%
%CMD%
if errorlevel 1 echo Error(s) found: code %ERRORLEVEL% ! && pause && exit /B %ERRORLEVEL%

set CMD=CGP115toTiff -o:testsq.tif -d -w:2
echo %CMD%
%CMD%
if errorlevel 1 echo Error(s) found: code %ERRORLEVEL% ! && pause && exit /B %ERRORLEVEL%


::start /W test.tif

