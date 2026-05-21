@echo off

set rootDirectory=%~dp0
set rootDirectory=%rootDirectory:\=/%

set compilerFlags=/nologo /W4 /c /Od /Zi /DUNICODE /D_UNICODE
set linkerFlags=/nologo /Out:test.exe /INCREMENTAL:NO /OPT:REF /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:"%rootDirectory%test.manifest" /DEBUG:FULL kernel32.lib user32.lib dwmapi.lib d3d12.lib dxgi.lib

if not defined visualStudioPath (
	for /f "tokens=1* delims=: " %%i in (
		'"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.VisualStudio.Workload.NativeDesktop'
	) do (
		if /i "%%i" equ "installationPath" (
			set visualStudioPath=%%j
		) else if /i "%%i" equ "installationVersion" (
			set visualStudioIDEVersion=%%j
		)
	)
)

if not defined DevEnvDir (
	set __VSCMD_ARG_NO_LOGO=1
	call "%visualStudioPath%\VC\Auxiliary\Build\vcvarsall.bat" x64
)

setlocal enabledelayedexpansion
if not exist "%rootDirectory%build" mkdir "%rootDirectory%build"
pushd "%rootDirectory%build"

for %%e in (obj, exe, pdb) do if exist *.%%e del *.%%e /q

set sourceFiles=
for /r "%rootDirectory%" %%i in (*.cpp) do (
	set sourceFiles=!sourceFiles! %%i
	echo %%i
)
cl %compilerFlags% !sourceFiles!

set objectFiles=
for /r "%rootDirectory%build" %%i in (*.obj) do (
	set objectFiles=!objectFiles! %%i
)
link %linkerFlags% !objectFiles!

popd
endlocal