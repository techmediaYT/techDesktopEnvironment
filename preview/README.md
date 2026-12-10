# techDE Preview

techDE Preview is a portable Windows-hosted Linux development VM for working on tDE. It boots Ubuntu 26.04 with **XFCE as the reliable everyday desktop** and SDDM as the display manager. tDE is checked out as editable source and built separately; it does not replace XFCE.

## Windows host
- 64-bit Windows 10/11.
- Portable QEMU runtime is bundled; no Windows driver, service, hypervisor, or kernel component is installed.
- Internet access is required during first boot to install Linux packages and clone/build tDE.
- Recommended: 8 GB host RAM. QEMU software emulation is slower than hardware acceleration.

## First launch
1. Download the single `techDE Preview.exe` and double-click it (or use the included CMD launcher).
2. On first launch, the EXE extracts its embedded QEMU runtime, Ubuntu image, and cloud-init seed into `%LOCALAPPDATA%\\techDE Preview`. This can take a while and requires several GB of free space.
3. First boot provisions Ubuntu, XFCE, SDDM, development dependencies, and the tDE source tree.
4. Sign in at SDDM using:
   - Username: `techDE`
   - Password: `tech.DE`
5. Use XFCE to edit `~/techDesktopEnvironment`. The first-boot build runs separately; XFCE stays available if it fails.

The desktop includes **Build and Install tDE** for rebuilding after source changes. Once installed, select the tDE session in SDDM to test it; select XFCE to return to the development desktop.

The VM disk is stored in `%LOCALAPPDATA%\\techDE Preview\\data\\techde-preview.qcow2`. Delete that `data` folder to reset. Shut down Linux from its desktop before closing the VM window.

## Safety and limitations
The login is a public demo credential. Do not reuse it or store sensitive personal data in this preview. Networking uses QEMU user-mode NAT with no inbound port forwarding. This is an experimental development environment, not a secure general-purpose Linux installation.
