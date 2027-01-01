@echo off
rem win.bat : programmes du banc d'essai avec MSVC (et MinGW), et code assembleur de MSVC
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
mkdir w
cl 2>&1 | findstr Version
for %%f in (xml json) do (
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=0 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\bench_%%f.obj
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=1 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\benchp_%%f.obj
)
set X=F2 Ft G
if "%A%"=="arm64" set X=F2 G
for %%v in (%X%) do (
  cl /nologo /O2 /IVariants\xml\v /c Variants\xml\v\%%v.c /Fow\%%v.obj /FAc /Faw\%%v.cod
  link /nologo w\bench_xml.obj w\%%v.obj /out:w\xml_%%v_msvc.exe
  link /nologo w\benchp_xml.obj w\%%v.obj /out:w\xmlpp_%%v_msvc.exe
)
for %%v in (PM PW) do (
  cl /nologo /O2 /IVariants\json\v /c Variants\json\v\%%v.c /Fow\%%v.obj /FAc /Faw\%%v.cod
  link /nologo w\bench_json.obj w\%%v.obj /out:w\json_%%v_msvc.exe
  link /nologo w\benchp_json.obj w\%%v.obj /out:w\jsonpp_%%v_msvc.exe
)
if "%A%"=="arm64" goto end
gcc -O2 -IVariants/xml/v -c Variants/xml/v/G.c -o w/G.o
g++ -std=c++17 -O2 -DLIBRARY=0 "-DFORMAT=\"xml.h\"" -I.. -I. -static bench.cpp w/G.o -o w/xml_G_mingw.exe
gcc -O2 -IVariants/json/v -c Variants/json/v/PW.c -o w/PW.o
g++ -std=c++17 -O2 -DLIBRARY=0 "-DFORMAT=\"json.h\"" -I.. -I. -static bench.cpp w/PW.o -o w/json_PW_mingw.exe
:end
dir w\*.exe
