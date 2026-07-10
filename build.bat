@echo off
REM ============================================================================
REM build.bat - Windows / MSVC build helper (mirror of the gcc Makefile).
REM
REM The project's canonical build is the Makefile (gcc). This script exists
REM because the dev machine has MSVC (cl.exe) rather than gcc. It sets up the
REM Visual Studio environment and builds the same variants with equivalent
REM flags (/O2 <-> -O2, /D <-> -D). clock_gettime is unavailable on MSVC, so
REM timer.h transparently uses QueryPerformanceCounter instead (see timer.h).
REM
REM Usage:
REM   build.bat            build the optimized benchmark binary (L_O2.exe)
REM   build.bat o0         build unoptimized (L_O0.exe)
REM   build.bat debug      build -O0 + DEBUG_AVL interpreter (L_debug.exe)
REM   build.bat stress     build+run AVL invariant stress test (-DDEBUG_AVL)
REM   build.bat test       build L_O2 then run the equivalence harness
REM   build.bat bench      build L_O2 then run the benchmark sweep
REM ============================================================================
setlocal
set VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" >nul 2>&1

set CFLAGS=/nologo /utf-8 /W3 /std:c11
set SRCS=lexer.c parser.c environment.c env_list.c env_hash.c env_bst.c env_avl.c builtins.c evaluator.c main.c

set TARGET=%1
if "%TARGET%"=="" set TARGET=o2

if "%TARGET%"=="o2" (
    cl %CFLAGS% /O2 /Fe:L_O2.exe %SRCS%
    goto :eof
)
if "%TARGET%"=="o0" (
    cl %CFLAGS% /Od /Zi /Fe:L_O0.exe %SRCS%
    goto :eof
)
if "%TARGET%"=="debug" (
    cl %CFLAGS% /Od /Zi /DDEBUG_AVL /Fe:L_debug.exe %SRCS%
    goto :eof
)
if "%TARGET%"=="stress" (
    cl %CFLAGS% /Od /Zi /DDEBUG_AVL /Fe:avl_stress.exe tests\avl_stress.c env_avl.c
    .\avl_stress.exe
    goto :eof
)
if "%TARGET%"=="test" (
    cl %CFLAGS% /O2 /Fe:L_O2.exe %SRCS%
    uv run python tests\run_equiv.py L_O2.exe
    goto :eof
)
if "%TARGET%"=="bench" (
    cl %CFLAGS% /O2 /Fe:L_O2.exe %SRCS%
    uv run python bench\runner.py L_O2.exe --out bench\results\data.csv --build "MSVC cl /O2 (no DEBUG_AVL), std=c11"
    uv run python bench\plot.py bench\results\data.csv
    goto :eof
)
echo unknown target "%TARGET%"
