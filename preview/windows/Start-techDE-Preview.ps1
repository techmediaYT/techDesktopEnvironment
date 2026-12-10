$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$QemuDir = Join-Path $Root 'runtime\qemu'
$Qemu = Join-Path $QemuDir 'qemu-system-x86_64.exe'
if (-not (Test-Path $Qemu)) { $Qemu = (Get-Command 'qemu-system-x86_64.exe' -ErrorAction SilentlyContinue).Source }
if (-not $Qemu) {
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.MessageBox]::Show("QEMU for Windows (64-bit) was not found.`n`nThe portable QEMU runtime is missing; re-extract the full techDE Preview package.", 'techDE Preview', 'OK', 'Information') | Out-Null
    exit 1
}
$Data = Join-Path $Root 'data'
New-Item -ItemType Directory -Force -Path $Data | Out-Null
$Disk = Join-Path $Data 'techde-preview.qcow2'
$Seed = Join-Path $Data 'seed.iso'
$Base = Join-Path $Data 'ubuntu-26.04-cloudimg-amd64.img'
$BasePackage = Join-Path $Root 'assets\ubuntu-26.04-cloudimg-amd64.img'
$SeedPackage = Join-Path $Root 'assets\seed.iso'
$QemuImg = Join-Path $QemuDir 'qemu-img.exe'
if (-not (Test-Path $QemuImg)) { $QemuImg = (Get-Command 'qemu-img.exe' -ErrorAction SilentlyContinue).Source }
if (-not $QemuImg) { throw 'qemu-img.exe is missing from the QEMU runtime.' }
if (-not (Test-Path $Base)) {
    if (-not (Test-Path $BasePackage)) { throw 'The packaged Ubuntu cloud image is missing from assets.' }
    Copy-Item $BasePackage $Base
}
if (-not (Test-Path $Disk)) {
    Write-Host 'Creating the techDE Preview virtual disk...'
    & $QemuImg create -f qcow2 -F qcow2 -b $Base $Disk 40G
    if ($LASTEXITCODE -ne 0) { throw 'Could not create the virtual disk.' }
}
if (-not (Test-Path $Seed)) {
    if (-not (Test-Path $SeedPackage)) { throw 'The packaged cloud-init seed ISO is missing from assets.' }
    Copy-Item $SeedPackage $Seed
}
Write-Host 'Starting techDE Preview. First boot provisions the Linux desktop and may take a while.'
$QemuCommonArgs = @('-L',(Join-Path $Root 'runtime\share\qemu'),'-name','techDE Preview','-cpu','qemu64,-apic','-smp','2','-m','4096','-display','sdl,gl=off','-vga','virtio','-device','virtio-net-pci,netdev=n1','-netdev','user,id=n1','-drive',"if=virtio,format=qcow2,file=$Disk",'-drive',"file=$Seed,media=cdrom,readonly=on",'-boot','order=c','-rtc','base=utc','-no-reboot')

# Prefer Windows Hypervisor Platform when this QEMU build supports it.
# WHPX is only used when Windows already has the platform available; no
# driver, service, or administrator installation is performed here.
$AccelHelp = (& $Qemu '-accel' 'help' 2>&1 | Out-String)
$WHPXAvailable = $AccelHelp -match '(?im)^\s*whpx\s*
if ($WHPXAvailable) {
    Write-Host 'WHPX support detected. Trying hardware-accelerated virtualization...'
    & $Qemu @('-machine','pc,accel=whpx') @QemuCommonArgs
    $WHPXExitCode = $LASTEXITCODE
    if ($WHPXExitCode -eq 0) { exit 0 }
    Write-Warning "WHPX could not run this VM (exit code $WHPXExitCode). Falling back to software emulation."
} else {
    Write-Host 'WHPX is not available in this portable QEMU build or Windows installation; using software emulation.'
}

& $Qemu @('-machine','pc,accel=tcg') @QemuCommonArgs
exit $LASTEXITCODE
