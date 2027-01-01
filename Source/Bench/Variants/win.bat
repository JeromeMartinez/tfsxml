@echo off
rem win.bat : programmes du banc d'essai avec MSVC et MinGW, et code assembleur de MSVC
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
mkdir w
mkdir p
cl 2>&1 | findstr Version
cl /nologo /O2 /IVariants\xml\v Variants\probe.c /Fow\probe.obj /Fep\probe_msvc.exe /FAc /Faw\probe.cod
gcc -O2 -IVariants/xml/v Variants/probe.c -o p/probe_mingw.exe
for %%f in (xml) do (
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=0 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\bench_%%f.obj
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=1 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\benchp_%%f.obj
)
for %%v in (F2 Fj Ft Fm) do (
  cl /nologo /O2 /IVariants\xml\v /c Variants\xml\v\%%v.c /Fow\%%v.obj /FAc /Faw\%%v.cod
  link /nologo w\bench_xml.obj w\%%v.obj /out:w\xml_%%v_msvc.exe
  link /nologo w\benchp_xml.obj w\%%v.obj /out:w\xmlpp_%%v_msvc.exe
)
cl /nologo /O2 /IVariants\json\v /c Variants\json\v\PM.c /Fow\PM.obj /FAc /Faw\PM.cod
dir w\*.exe p\*.exe
