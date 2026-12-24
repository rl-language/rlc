@rem Enters the visual studio developer shell and the conda environment.
@for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do @set VSDIR=%%i
@call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
@if not defined CONDA_PREFIX set CONDA_PREFIX=%MAMBA_ROOT_PREFIX%\envs\rlc
@rem conda-forge keeps split-file, not and FileCheck apart from the tools that
@rem lit looks for
@if exist "%CONDA_PREFIX%\Library\libexec\llvm" copy /y "%CONDA_PREFIX%\Library\libexec\llvm\*.exe" "%CONDA_PREFIX%\Library\bin" >nul
@rem Git provides diff and the like, and comes last because its link.exe is not
@rem the linker.
@set PATH=%CONDA_PREFIX%;%CONDA_PREFIX%\Library\bin;%CONDA_PREFIX%\Scripts;%CONDA_PREFIX%\bin;%PATH%;%ProgramFiles%\Git\usr\bin
@set PYTHONUTF8=1
