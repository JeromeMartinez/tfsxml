@echo off
rem win.bat : programmes C du banc d'essai avec MSVC, clang-cl et MinGW
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
mkdir w
cl 2>&1 | findstr Version
for %%f in (xml json) do (
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=0 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\bench_%%f.obj
  cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=1 "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\benchp_%%f.obj
)
for %%v in (J0 PM) do (
  cl /nologo /O2 /IVariants\json\v /c Variants\json\v\%%v.c /Fow\%%v.obj
  clang-cl /nologo /O2 /IVariants\json\v /c Variants\json\v\%%v.c /Fow\%%v_clang.obj
  link /nologo w\bench_json.obj w\%%v.obj /out:w\json_%%v_msvc.exe
  link /nologo w\bench_json.obj w\%%v_clang.obj /out:w\json_%%v_clangcl.exe
  link /nologo w\benchp_json.obj w\%%v.obj /out:w\jsonpp_%%v_msvc.exe
  gcc -O2 -IVariants/json/v -c Variants/json/v/%%v.c -o w/%%v.o
  g++ -std=c++17 -O2 -DLIBRARY=0 "-DFORMAT=\"json.h\"" -I.. -I. -static bench.cpp w/%%v.o -o w/json_%%v_mingw.exe
)
for %%v in (T0 F2) do (
  cl /nologo /O2 /IVariants\xml\v /c Variants\xml\v\%%v.c /Fow\%%v.obj
  clang-cl /nologo /O2 /IVariants\xml\v /c Variants\xml\v\%%v.c /Fow\%%v_clang.obj
  link /nologo w\bench_xml.obj w\%%v.obj /out:w\xml_%%v_msvc.exe
  link /nologo w\bench_xml.obj w\%%v_clang.obj /out:w\xml_%%v_clangcl.exe
  link /nologo w\benchp_xml.obj w\%%v.obj /out:w\xmlpp_%%v_msvc.exe
  gcc -O2 -IVariants/xml/v -c Variants/xml/v/%%v.c -o w/%%v.o
  g++ -std=c++17 -O2 -DLIBRARY=0 "-DFORMAT=\"xml.h\"" -I.. -I. -static bench.cpp w/%%v.o -o w/xml_%%v_mingw.exe
)
dir w\*.exe
