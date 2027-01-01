@echo off
rem win.bat : programmes du banc d'essai avec MSVC (et MinGW), et code assembleur de MSVC
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
mkdir w
cl 2>&1 | findstr Version
cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=0 "/DFORMAT=\"xml.h\"" /IVariants\xml\h4 /I.. /I. /c bench.cpp /Fow\bench_xml.obj
for %%h in (h4 h6) do (
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=1 "/DFORMAT=\"xml.h\"" /IVariants\xml\%%h /I.. /I. /c bench.cpp /Fow\benchp_%%h.obj /FAc /Faw\benchp_%%h.cod
)
for %%v in (G K) do (
  cl /nologo /O2 /IVariants\xml\v /c Variants\xml\v\%%v.c /Fow\%%v.obj /FAc /Faw\%%v.cod
  link /nologo w\bench_xml.obj w\%%v.obj /out:w\xml_%%v_msvc.exe
)
link /nologo w\benchp_h4.obj w\G.obj /out:w\xmlpp_Gh4_msvc.exe
link /nologo w\benchp_h4.obj w\K.obj /out:w\xmlpp_Kh4_msvc.exe
link /nologo w\benchp_h6.obj w\K.obj /out:w\xmlpp_Kh6_msvc.exe
if "%A%"=="arm64" goto end
gcc -O2 -IVariants/xml/v -c Variants/xml/v/K.c -o w/K.o
for %%h in (h4 h6) do (
  g++ -std=c++17 -O2 -DLIBRARY=1 "-DFORMAT=\"xml.h\"" -IVariants/xml/%%h -I.. -I. -static bench.cpp w/K.o -o w/xmlpp_K%%h_mingw.exe
)
:end
dir w\*.exe
