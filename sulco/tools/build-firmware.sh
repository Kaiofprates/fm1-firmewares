#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Compila o firmware SULCO para o M-VAVE FM-1 real no Linux (Wine + PowerShell 7 + PI32).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${FM1_PI32_TOOLCHAIN:?Defina FM1_PI32_TOOLCHAIN com a pasta do toolchain JieLi 2.5.3}"
cd "$ROOT"
pwsh -NoProfile -File sdk/Build.ps1 -Toolchain "$FM1_PI32_TOOLCHAIN" -Output build/Sulco-FM1.fwsc
