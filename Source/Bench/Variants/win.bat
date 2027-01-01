@echo off
rem win.bat : programmes du banc d'essai avec MSVC (et MinGW) : version publiee et version finale
set A=64
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set A=arm64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars%A%.bat"
mkdir w
set VS=Rl Rx
cl 2>&1 | findstr Version
for %%l in (0 1) do (
  for %%f in (json) do (
    cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=%%l "/DFORMAT=\"%%f.h\"" /IVariants\%%f\h0 /I.. /I. /c bench.cpp /Fow\b_%%f_%%l_old.obj
    cl /nologo /O2 /EHsc /std:c++17 /DLIBRARY=%%l "/DFORMAT=\"%%f.h\"" /I.. /I. /c bench.cpp /Fow\b_%%f_%%l_new.obj
  )
)
cl /nologo /O2 /IVariants\json\h0\tfsjson /c Variants\json\v\J0.c /Fow\json_J0.obj
for %%v in (%VS%) do cl /nologo /O2 /I..\tfsjson /c Variants\json\v\%%v.c /Fow\json_%%v.obj
cl /nologo /O2 /EHsc /std:c++17 /DJSON /IVariants\json\h0 /c Variants\jp\part.cpp /Fow\p_old.obj
cl /nologo /O2 /EHsc /std:c++17 /DJSON /I.. /c Variants\jp\part.cpp /Fow\p_new.obj
mkdir p
for %%k in (0 1 2 3) do cl /nologo /O2 /Gy- /DPAD=%%k /c Variants\pad.c /Fow\pad_%%k.obj
for %%k in (0 1 2 3) do for %%l in (0 1) do (
  link /nologo w\pad_%%k.obj w\json_J0.obj w\b_json_%%l_old.obj /out:w\json_%%l_J0_msvc_%%k.exe
  for %%v in (%VS%) do link /nologo w\pad_%%k.obj w\json_%%v.obj w\b_json_%%l_new.obj /out:w\json_%%l_%%v_msvc_%%k.exe
)
for %%k in (0 1 2 3) do (
  link /nologo w\pad_%%k.obj w\json_J0.obj w\p_old.obj /out:p\J0_%%k.exe
  for %%v in (%VS%) do link /nologo w\pad_%%k.obj w\json_%%v.obj w\p_new.obj /out:p\%%v_%%k.exe
)
:end
dir w\*.exe
