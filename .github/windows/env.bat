@rem Enters the visual studio developer shell and the conda environment.
@for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do @set VSDIR=%%i
@call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
@if not defined CONDA_PREFIX set CONDA_PREFIX=%MAMBA_ROOT_PREFIX%\envs\rlc
@rem split-file, not and FileCheck are in libexec. Git provides diff and the
@rem like, and comes last because its link.exe is not the linker.
@set PATH=%CONDA_PREFIX%;%CONDA_PREFIX%\Library\bin;%CONDA_PREFIX%\Library\libexec\llvm;%CONDA_PREFIX%\Scripts;%CONDA_PREFIX%\bin;%PATH%;%ProgramFiles%\Git\usr\bin
@set PYTHONUTF8=1
