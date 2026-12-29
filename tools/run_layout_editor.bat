@echo off
title Metro360 Redux - Layout Editor
python "%~dp0layout_editor.py" %*
if errorlevel 1 pause
