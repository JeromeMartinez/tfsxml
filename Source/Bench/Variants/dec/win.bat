@echo off
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
cd Variants\dec
mkdir p
cl 2>&1 | findstr Version
for %%v in (Cm Dw Ek) do cl /nologo /O2 /I..\json\v "/DLIB=\"../json/v/%%v.c\"" decv.c /Fop\ /Fep\json_%%v.exe
for %%v in (Hp In Jk) do cl /nologo /O2 /I..\xml\v "/DLIB=\"../xml/v/%%v.c\"" decx.c /Fop\ /Fep\xml_%%v.exe
for %%v in (Cm Dw Ek) do cl /nologo /O2 /DPLAIN=1 /I..\json\v "/DLIB=\"../json/v/%%v.c\"" decv.c /Fop\ /Fep\plain_json_%%v.exe
for %%v in (Hp In Jk) do cl /nologo /O2 /DPLAIN=1 /I..\xml\v "/DLIB=\"../xml/v/%%v.c\"" decx.c /Fop\ /Fep\plain_xml_%%v.exe
cl /nologo /O2 /c /FAs /Fap\json.asm /I..\json\v ..\json\v\Ek.c /Fop\
cl /nologo /O2 /c /FAs /Fap\xml.asm /I..\xml\v ..\xml\v\Jk.c /Fop\
dir p\*.exe
