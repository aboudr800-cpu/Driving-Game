@echo off
cd /d "%~dp0"
where node >nul 2>nul || (echo Node is missing. In a terminal: winget install OpenJS.NodeJS.LTS & pause & exit /b 1)
node tools\unreal\build.mjs
pause
