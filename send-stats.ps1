# Sends CPU, GPU and RAM stats to the ESP32 about once a second. Stop with Ctrl+C.
# Line format, read by src/main.cpp:  cpu%,cpuTempC,gpu%,gpuTempC,ram%   (-1 = not available)
param([string]$Port, [int]$Seconds = 0)  # -Seconds 0 runs until stopped

function Find-Esp32Port {
    $board = Get-CimInstance Win32_PnPEntity -Filter "PNPDeviceID LIKE 'USB\\VID_10C4&PID_EA60%'" | Select-Object -First 1
    if ($board.Name -match '\((COM\d+)\)') { $Matches[1] }
}

function Get-StatsLine {
    $cpu = (Get-CimInstance Win32_PerfFormattedData_Counters_ProcessorInformation -Filter "Name='_Total'").PercentProcessorUtility
    $cpu = if ($null -eq $cpu) { -1 } else { [math]::Min(100, [int]$cpu) }  # can pass 100 in turbo

    $gpu = $gpuTemp = -1
    $smi = nvidia-smi --query-gpu=utilization.gpu,temperature.gpu --format=csv,noheader,nounits 2>$null | Select-Object -First 1
    if ($smi -match '^(\d+), (\d+)$') { $gpu = $Matches[1]; $gpuTemp = $Matches[2] }

    $os = Get-CimInstance Win32_OperatingSystem
    $ram = [int](100 * (1 - $os.FreePhysicalMemory / $os.TotalVisibleMemorySize))

    # Windows has no CPU temperature of its own, so this comes from LibreHardwareMonitor's web server.
    # shortcut: this is the "CPU Package" sensor id on an i7-7700, look it up again after a CPU change
    try {
        $sensor = Invoke-RestMethod 'http://127.0.0.1:8085/Sensor?action=Get&id=/intelcpu/0/temperature/6' -TimeoutSec 1
        $cpuTemp = [int]$sensor.value
    } catch { $cpuTemp = -1 }  # LibreHardwareMonitor is not running

    "$cpu,$cpuTemp,$gpu,$gpuTemp,$ram"
}

$stopAt = if ($Seconds) { (Get-Date).AddSeconds($Seconds) } else { [datetime]::MaxValue }
while ((Get-Date) -lt $stopAt) {
    $name = if ($Port) { $Port } else { Find-Esp32Port }
    if (-not $name) { Write-Host 'ESP32 not found on USB, retrying...'; Start-Sleep 3; continue }
    $serial = New-Object System.IO.Ports.SerialPort $name, 115200
    $serial.WriteTimeout = 2000
    try {
        $serial.Open()
        Write-Host "Sending to $name"
        while ((Get-Date) -lt $stopAt) {
            $line = Get-StatsLine
            $serial.Write("$line`n")
            Start-Sleep -Milliseconds 600
            Write-Host "$line   board: $($serial.ReadExisting().Trim())"
        }
    } catch {
        Write-Host "Lost ${name}: $($_.Exception.Message)"
        Start-Sleep 3
    } finally {
        $serial.Dispose()
    }
}
