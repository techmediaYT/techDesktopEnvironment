$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$QemuDir = Join-Path $Root 'runtime\qemu'
$Qemu = Join-Path $QemuDir 'qemu-system-x86_64.exe'
if (-not (Test-Path $Qemu)) { $Qemu = (Get-Command 'qemu-system-x86_64.exe' -ErrorAction SilentlyContinue).Source }
if (-not $Qemu) {
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.MessageBox]::Show("QEMU for Windows (64-bit) was not found.`n`nPlace qemu-system-x86_64.exe and its DLLs in runtime\qemu. No administrator installation is performed.", 'techDE Preview', 'OK', 'Information') | Out-Null
    exit 1
}
$Data = Join-Path $Root 'data'
New-Item -ItemType Directory -Force -Path $Data | Out-Null
$Disk = Join-Path $Data 'techde-preview.qcow2'
$Seed = Join-Path $Data 'seed.iso'
$Base = Join-Path $Data 'ubuntu-26.04-cloudimg-amd64.img'
$BaseUrl = 'https://cloud-images.ubuntu.com/releases/26.04/release/ubuntu-26.04-server-cloudimg-amd64.img'
$QemuImg = Join-Path $QemuDir 'qemu-img.exe'
if (-not (Test-Path $QemuImg)) { $QemuImg = (Get-Command 'qemu-img.exe' -ErrorAction SilentlyContinue).Source }
if (-not $QemuImg) { throw 'qemu-img.exe is missing from the QEMU runtime.' }
$CloudLocalDs = Join-Path $QemuDir 'cloud-localds.exe'
if (-not (Test-Path $CloudLocalDs)) { throw 'cloud-localds.exe is missing from runtime\qemu.' }
if (-not (Test-Path $Base)) {
    Write-Host 'Downloading official Ubuntu 26.04 cloud image (first run only)...'
    Invoke-WebRequest -Uri $BaseUrl -OutFile ($Base + '.part')
    Move-Item ($Base + '.part') $Base
}
if (-not (Test-Path $Disk)) {
    Write-Host 'Creating the techDE Preview virtual disk...'
    & $QemuImg create -f qcow2 -F qcow2 -b $Base $Disk 40G
    if ($LASTEXITCODE -ne 0) { throw 'Could not create the virtual disk.' }
}
if (-not (Test-Path $Seed)) {
    Write-Host 'Creating first-boot provisioning media...'
    & $CloudLocalDs $Seed (Join-Path $Root 'cloud-init\user-data') (Join-Path $Root 'cloud-init\meta-data')
    if ($LASTEXITCODE -ne 0) { throw 'Could not create cloud-init seed media.' }
}
Write-Host 'Starting techDE Preview. First boot provisions the Linux desktop and may take a while.'
$Args = @('-name','techDE Preview','-machine','q35,accel=tcg','-cpu','max','-smp','4','-m','6144','-display','sdl,gl=off','-vga','virtio','-device','virtio-net-pci,netdev=n1','-netdev','user,id=n1','-drive',"if=virtio,format=qcow2,file=$Disk",'-drive',"file=$Seed,media=cdrom,readonly=on",'-boot','order=c','-rtc','base=utc','-no-reboot')
& $Qemu @Args
exit $LASTEXITCODE
