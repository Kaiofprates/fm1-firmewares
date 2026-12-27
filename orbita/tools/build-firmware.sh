#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Compila o Orbita-FM1.fwsc no Linux com o toolchain Windows da JieLi via Wine 32 bits.
#
#   FM1_PI32_TOOLCHAIN  pasta pi32 do JieLi 2.5.3 (innoextract 2.5.3.exe)
#   PWSH                PowerShell 7 (padrao: pwsh)
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
: "${FM1_PI32_TOOLCHAIN:?Defina a pasta pi32 do toolchain JieLi 2.5.3}"
mkdir -p "$root/build/linux/home"
cat > "$root/build/linux/run-exe" <<EOF
#!/usr/bin/env bash
exec env -i HOME="$root/build/linux/home" PATH=/usr/bin:/bin LANG=C.UTF-8 \\
  WINEPREFIX="\${FM1_WINEPREFIX:-$root/build/linux/wine}" WINEARCH=win32 WINEDEBUG=-all wine "\$@"
EOF
chmod +x "$root/build/linux/run-exe"
script="$root/build/linux/Build.ps1"
sed -e "s|\$PSScriptRoot|'$root/sdk'|g" \
    -e "s|+ *'\\\\'|+ '/'|g" -e "s|'\\\\build\\\\'|'/build/'|g" \
    -e "s|try { & \$program @arguments;|try { if (\$program.EndsWith('.exe')) { \& '$root/build/linux/run-exe' \$program @arguments } else { \& \$program @arguments };|" \
    -e "s|= & (Join-Path \$bin 'llvm-nm.exe')|= \& '$root/build/linux/run-exe' (Join-Path \$bin 'llvm-nm.exe')|" \
    "$root/sdk/Build.ps1" > "$script"
DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 "${PWSH:-pwsh}" -NoProfile -File "$script" -FirmwareOnly -Toolchain "$FM1_PI32_TOOLCHAIN"
output="$root/build/dx7/generated/FM1_OFFICIAL_OPEN.fwsc"
cp "$output" "$root/build/Orbita-FM1.fwsc"
sha256sum "$root/build/Orbita-FM1.fwsc"
