#!/bin/sh
#===- cmake/zynq/qemu-zynq.sh ---------------------------------------------===//
#*                                                      *
#*   __ _  ___ _ __ ___  _   _   _____   _ _ __   __ _  *
#*  / _` |/ _ \ '_ ` _ \| | | | |_  / | | | '_ \ / _` | *
#* | (_| |  __/ | | | | | |_| |  / /| |_| | | | | (_| | *
#*  \__, |\___|_| |_| |_|\__,_| /___|\__, |_| |_|\__, | *
#*     |_|                           |___/          |_| *
#===-----------------------------------------------------------------------===//
# SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
# Permission is hereby granted, free of charge, to any person obtaining
# a copy of this software and associated documentation files (the
# “Software”), to deal in the Software without restriction, including
# without limitation the rights to use, copy, modify, merge, publish,
# distribute, sublicense, and/or sell copies of the Software, and to
# permit persons to whom the Software is furnished to do so, subject to
# the following conditions:
#
# The above copyright notice and this permission notice shall be
# included in all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
# EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
# MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
# NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
# LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
# OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
# WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#===-----------------------------------------------------------------------===//
#
# Runs a bare-metal program on QEMU's Zynq-7000 machine (xilinx-zynq-a9).
# The program's arguments are passed to it with semihosting, which also
# carries its output and exit status.
#
# Usage: qemu-zynq.sh program [arguments...]
#
# Set QEMU_SYSTEM_ARM to use a QEMU other than the qemu-system-arm on PATH.
set -eu

if [ $# -lt 1 ]; then
  echo "Usage: $0 program [arguments...]" >&2
  exit 2
fi

program=$1
shift

# QEMU separates options with commas, so a comma in an argument is doubled.
escape() {
  printf '%s' "$1" | sed 's/,/,,/g'
}

config="enable=on,target=native,arg=$(escape "$(basename "$program")")"
for argument in "$@"; do
  config="$config,arg=$(escape "$argument")"
done

exec "${QEMU_SYSTEM_ARM:-qemu-system-arm}" \
  -M xilinx-zynq-a9 \
  -nographic -monitor none -serial null \
  -semihosting-config "$config" \
  -kernel "$program"
