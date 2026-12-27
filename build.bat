@echo off
setlocal
echo Building StarHide v2.0.0 (OS + All-Manufacturers Device Spoofer)...
where make >nul 2>&1
if errorlevel 1 (
    echo Install MSYS2 MinGW-w64 (mingw-w64-x86_64-gcc, mingw-w64-i686-gcc, make) and run: make all
    exit /b 1
)
make -j4 all
if errorlevel 1 exit /b 1
echo Build complete: dist\StarHide-2.0.0\
