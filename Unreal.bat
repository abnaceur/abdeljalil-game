@echo off
cd /d "%~dp0"
py -3 Tools\unreal.py %*
exit /b %errorlevel%
