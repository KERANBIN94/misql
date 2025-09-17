@echo off
echo Building MiSQL Database System...
echo.

REM 创建构建目录
if not exist "build" mkdir build
cd build

REM 配置CMake
echo Configuring with CMake...
cmake ..
if %ERRORLEVEL% neq 0 (
    echo CMake configuration failed!
    pause
    exit /b 1
)

REM 编译项目
echo.
echo Building project...
cmake --build . --config Release
if %ERRORLEVEL% neq 0 (
    echo Build failed!
    pause
    exit /b 1
)

echo.
echo Build completed successfully!
echo.
echo Executables created:
echo   - misql.exe          (main database system)
echo   - test_lexer.exe     (lexer tests)
echo   - test_parser.exe    (parser tests) 
echo   - test_storage.exe   (storage tests)
echo.
echo Run 'misql.exe' to start the database system.
echo Run 'ctest' to run all tests.
echo.
pause