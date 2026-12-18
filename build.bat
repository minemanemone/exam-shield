@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"

rem 괄호가 들어간 %ProgramFiles(x86)% 를 괄호 묶음 안에서 쓰면 파싱이 깨지므로 미리 받아 둔다
set "PF86=%ProgramFiles(x86)%"
set "PF=%ProgramFiles%"

echo ==========================================================
echo   AI 안경 커닝 방지 시험지 - 전체 빌드
echo ==========================================================
echo.

rem ---- [1/4] Visual Studio 환경 ----
if defined VCINSTALLDIR (
    echo [1/4] Visual Studio 환경: 이미 설정됨
    goto :vsready
)
call :findvs
if not defined VCVARS (
    echo [오류] Visual Studio의 C++ 빌드 도구를 찾지 못했습니다.
    echo        Visual Studio Installer에서 "C++를 사용한 데스크톱 개발"을 설치하세요.
    echo        g++ 환경이라면 README.md의 make 사용법을 보세요.
    goto :fail
)
echo [1/4] Visual Studio 환경 설정 중...
echo        %VCVARS%
call "%VCVARS%" >nul
if errorlevel 1 (
    echo [오류] Visual Studio 환경 설정에 실패했습니다.
    goto :fail
)
:vsready
echo.

rem ---- [2/4] glasses_exam (최종 프로그램) ----
echo [2/4] glasses_exam 빌드 중...
pushd glasses_exam
if not exist .build mkdir .build
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /Fe:glasses_exam.exe /Fo:.build\ src\main.cpp ws2_32.lib >.build\build.log 2>&1
if errorlevel 1 (
    echo        실패 - 아래 내용을 확인하세요 ^(glasses_exam\.build\build.log^)
    type .build\build.log
    popd
    goto :fail
)
echo        완료 -^> glasses_exam\glasses_exam.exe
popd
echo.

rem ---- [3/4] 자체 점검 ----
echo [3/4] 자체 점검 ^(움직임 엔진 테스트^)...
pushd glasses_exam
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /I src /Fe:run_tests.exe /Fo:.build\ tests\test_display.cpp >.build\test_build.log 2>&1
if errorlevel 1 (
    echo        테스트 빌드 실패 ^(glasses_exam\.build\test_build.log^)
    type .build\test_build.log
    popd
    goto :fail
)
call .\run_tests.exe
if errorlevel 1 (
    popd
    echo        테스트 실패
    goto :fail
)
popd
echo.

rem ---- [4/4] exam-shield (필터 + CBT) ----
echo [4/4] exam-shield 빌드 중...
where cmake >nul 2>&1
if errorlevel 1 (
    echo        건너뜀: cmake를 찾지 못했습니다.
    echo        Visual Studio Installer에서 "C++ CMake 도구"를 설치하면 됩니다.
    goto :done
)
pushd exam-shield
cmake -S . -B build >build_cmake.log 2>&1
if errorlevel 1 (
    echo        cmake 설정 실패 ^(exam-shield\build_cmake.log^)
    popd
    goto :fail
)
cmake --build build >>build_cmake.log 2>&1
if errorlevel 1 (
    echo        빌드 실패 ^(exam-shield\build_cmake.log^)
    popd
    goto :fail
)
if exist build\Debug\shield.exe (
    echo        완료 -^> exam-shield\build\Debug\shield.exe
) else (
    echo        완료 -^> exam-shield\build\shield.exe
)
popd

:done
echo.
echo ==========================================================
echo   빌드 완료. 실행 방법:
echo ==========================================================
echo.
echo   cd glasses_exam
echo   .\glasses_exam.exe              메뉴
echo   .\glasses_exam.exe --attack     촬영 공격 시뮬레이션
echo   .\glasses_exam.exe --alternate  프레임 교대 시뮬레이션
echo   .\glasses_exam.exe --serve      http://localhost:8080
echo.
echo   cd exam-shield
echo   .\build\Debug\shield.exe        필터 4종 + CBT 프레임 교대
echo.
echo   ^(cmd에서는 실행 파일 앞의 .\ 를 빼면 "명령을 찾을 수 없습니다"가 납니다^)
echo.
pause
exit /b 0

:fail
echo.
pause
exit /b 1

rem ======== Visual Studio 위치 찾기 ========
:findvs
set "VCVARS="
set "VSDIR=%PF86%\Microsoft Visual Studio\Installer"
rem vcvars64.bat 는 내부에서 vswhere 를 "현재 폴더" 기준으로 실행한다.
rem 현재 폴더를 실행 경로에서 빼는 설정이 켜진 PC에서는 그게 실패하므로,
rem PATH 에 Installer 폴더를 미리 넣어 둔다. 그러면 아래 vswhere 호출도 같이 해결된다.
if exist "%VSDIR%\vswhere.exe" set "PATH=%VSDIR%;%PATH%"
if not exist "%VSDIR%\vswhere.exe" goto :findvs_fallback
for /f "usebackq tokens=*" %%i in (`vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if defined VCVARS exit /b 0
:findvs_fallback
for %%v in (2022 2019) do (
    for %%e in (Enterprise Professional Community BuildTools) do (
        if exist "%PF%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%PF%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat"
        if exist "%PF86%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%PF86%\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat"
    )
)
exit /b 0
