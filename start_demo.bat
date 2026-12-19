@echo off
title Start Demo - TCP Load Balancer
echo ============================================================
echo   Starting TCP Load Balancer & 3 Backend Instances
echo ============================================================
echo.

echo [1/4] Starting Backend 1 on port 9001...
start "Backend Server 1 (Port 9001)" cmd /k "echo_server.exe 9001"
timeout /t 1 /nobreak >nul

echo [2/4] Starting Backend 2 on port 9002...
start "Backend Server 2 (Port 9002)" cmd /k "echo_server.exe 9002"
timeout /t 1 /nobreak >nul

echo [3/4] Starting Backend 3 on port 9003...
start "Backend Server 3 (Port 9003)" cmd /k "echo_server.exe 9003"
timeout /t 1 /nobreak >nul

echo [4/4] Starting Load Balancer on port 8080 (Round Robin)...
start "TCP Load Balancer Dashboard (Port 8080)" cmd /k "lb.exe --port 8080 --algorithm rr --health-interval 3"

echo.
echo ============================================================
echo   All components launched in separate windows!
echo   To test traffic, run: run_test.bat
echo   Or run: test_client.exe
echo ============================================================
pause
