@echo off
echo Setting up Python virtual environment...

cd /d "%~dp0.."

python --version >nul 2>&1
if %errorlevel% neq 0 (
    echo [Error] Python is not installed or not in your PATH.
    pause
    exit /b 1
)

if not exist ".venv\" (
    echo Creating .venv folder...
    python -m venv .venv
) else (
    echo .venv already exists.
)

echo Installing requirements...
".venv\Scripts\python.exe" -m pip install --upgrade pip
".venv\Scripts\python.exe" -m pip install -r scripts\requirements.txt

echo.
echo Environment setup complete!
echo To generate def files, you can now run:
echo .venv\Scripts\python.exe scripts\make_proxy_def.py "Path\To\Game.dll"
pause