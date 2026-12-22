@echo off
set VS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /EHsc /O2 /std:c++17 /I"%VS%\DIA SDK\include" pdbtypes.cpp /link /LIBPATH:"%VS%\DIA SDK\lib\amd64" ole32.lib oleaut32.lib
