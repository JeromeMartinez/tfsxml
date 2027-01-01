@echo off
rem win.bat : programmes du banc d'essai avec MSVC (et MinGW) : version publiee et version finale
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
mkdir w
cl 2>&1 | findstr Version
for %%l in (0 1) do (
  for %%f in (json xml) do (
    cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=%%l "/DFORMAT=\"%%f.h\"" /IVariants\%%f\h0 /I.. /I. /c bench.cpp /Fow\b_%%f_%%l_old.obj
    cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=%%l "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\b_%%f_%%l_new.obj
  )
)
cl /nologo /O2 /IVariants\json\h0\tfsjson /c Variants\json\v\J0.c /Fow\json_old.obj
cl /nologo /O2 /I..\tfsjson /c ..\tfsjson\tfsjson.c /Fow\json_new.obj
cl /nologo /O2 /IVariants\xml\h0\tfsxml /c Variants\xml\v\T0.c /Fow\xml_old.obj
cl /nologo /O2 /I..\tfsxml /c ..\tfsxml\tfsxml.c /Fow\xml_new.obj
for %%l in (0 1) do (
  for %%f in (json xml) do (
    for %%v in (old new) do link /nologo w\b_%%f_%%l_%%v.obj w\%%f_%%v.obj /out:w\%%f_%%l_%%v_msvc.exe
  )
)
if "%A%"=="arm64" goto end
gcc -O2 -I../tfsjson -c ../tfsjson/tfsjson.c -o w/json_new.o
gcc -O2 -I../tfsxml -c ../tfsxml/tfsxml.c -o w/xml_new.o
for %%f in (json xml) do g++ -std=c++17 -O2 -DLIBRARY=0 "-DFORMAT=\"%%f.h\"" -I.. -I. -static bench.cpp w/%%f_new.o -o w/%%f_0_new_mingw.exe
:end
dir w\*.exe
