@echo off
title Test Client Traffic Generator
echo ============================================================
echo   Sending test requests through TCP Load Balancer (port 8080)
echo ============================================================
echo.
test_client.exe 9 8080
pause
