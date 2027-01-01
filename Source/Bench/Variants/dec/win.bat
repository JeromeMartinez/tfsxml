@echo off
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
cd Variants\dec
mkdir p
cl 2>&1 | findstr Version
for %%v in (Cm Dg) do cl /nologo /O2 /I..\json\v "/DLIB=\"../json/v/%%v.c\"" decv.c /Fop\ /Fep\json_%%v.exe
for %%v in (Hp Ij) do cl /nologo /O2 /I..\xml\v "/DLIB=\"../xml/v/%%v.c\"" decx.c /Fop\ /Fep\xml_%%v.exe
dir p\*.exe
