param (
    [switch]$Pristine,
    [switch]$Flash
)

# 1. Tu dong tim kiem NCS Toolchain neu chua co trong PATH
if (-not (Get-Command "west" -ErrorAction SilentlyContinue)) {
    Write-Host "Tim kiem Nordic Toolchain trong C:\ncs\toolchains..." -ForegroundColor Cyan
    $toolchains = Get-ChildItem "C:\ncs\toolchains" -Directory -ErrorAction SilentlyContinue
    if ($toolchains) {
        $tc = $toolchains[0].FullName
        Write-Host "Phat hien Toolchain: $tc" -ForegroundColor Green
        $env:PATH = "$tc;$tc\mingw64\bin;$tc\bin;$tc\opt\bin;$tc\opt\bin\Scripts;$tc\nrfutil\bin;$tc\opt\zephyr-sdk\gnu\arm-zephyr-eabi\bin;$tc\opt\zephyr-sdk\gnu\riscv64-zephyr-elf\bin;" + $env:PATH
        $env:PYTHONPATH = "$tc\opt\bin;$tc\opt\bin\Lib;$tc\opt\bin\Lib\site-packages"
        $env:ZEPHYR_TOOLCHAIN_VARIANT = "zephyr"
        $env:ZEPHYR_SDK_INSTALL_DIR = "$tc\opt\zephyr-sdk"
        
        $ncs_sdk = Get-ChildItem "C:\ncs" -Directory -Filter "v*" -ErrorAction SilentlyContinue
        if ($ncs_sdk) {
            $env:ZEPHYR_BASE = "$($ncs_sdk[0].FullName)\zephyr"
        }
    }
}

# 2. Xac dinh lenh build
$buildCmd = "west build --no-sysbuild -b nrf52840dk/nrf52840 ."
if ($Pristine) {
    $buildCmd = "west build -p always --no-sysbuild -b nrf52840dk/nrf52840 ."
}

Write-Host "`n>>> Dang bien dich firmware: $buildCmd" -ForegroundColor Cyan
Invoke-Expression $buildCmd

if ($LASTEXITCODE -eq 0) {
    Write-Host "`n[THANH CONG] File hex san sang tai build/zephyr/zephyr.hex" -ForegroundColor Green
    if ($Flash) {
        Write-Host "`n>>> Dang nap vao chip qua OpenOCD (ST-Link)..." -ForegroundColor Cyan
        openocd -f openocd.cfg -c "flash_nrf"
    }
} else {
    Write-Host "`n[THAT BAI] Qua trinh bien dich gap loi." -ForegroundColor Red
}
