# techDE Preview

techDE Preview is a portable QEMU virtual machine for trying the real tDE Linux session from Windows. It boots Ubuntu 26.04, starts SDDM, and offers the native `techcompositor-session` Wayland session.

## Host requirements
- 64-bit Windows 10/11.
- QEMU for Windows x86-64, including its runtime DLLs and `qemu-img.exe`.
- `cloud-localds.exe` to create the first-boot cloud-init seed ISO.
- Internet access for the first guest boot.
- Recommended: 8 GB host RAM and 4 CPU cores available. Software emulation is slower than hardware acceleration.

No Windows driver, service, hypervisor, or kernel component is installed. QEMU runs as a normal user process. Place the QEMU tools in `runtime/qemu/`.

## Start
1. Extract the package.
2. Put QEMU's Windows runtime in `runtime/qemu/`.
3. Double-click `Start techDE Preview.cmd`.
4. On first boot, the guest installs tDE and its dependencies; this takes longer than subsequent boots.
5. Log in at SDDM:
   - Username: `techDE`
   - Password: `tech.DE`

This is a public demo credential. Do not reuse it, expose the guest to a bridged network, or store personal data in this preview. The VM uses QEMU user-mode NAT with no inbound port forwarding.

The VM disk is in `data/techde-preview.qcow2`. Delete `data/` to reset. Shut down from the tDE power menu before closing QEMU.

## Notes
- This is a real Linux guest running native tDE binaries, not a browser mock-up.
- QEMU TCG avoids requiring Hyper-V/WHPX or a privileged virtualization driver; expect slower performance.
- The guest is based on the official Ubuntu 26.04 cloud image and provisions from this repository's current `main` branch.
- Experimental preview, not a secure general-purpose Linux installation.
