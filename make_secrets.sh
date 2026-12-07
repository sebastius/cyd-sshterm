#!/bin/bash
# Generates src/secrets.h. Usage: ./make_secrets.sh <wifi-ssid> <ssh-host> <ssh-user> [host-sha256-fingerprint] [command]
# The Wi-Fi password is read from the terminal (not echoed) so it never lands in shell history.
set -e
cd "$(dirname "$0")"
read -rsp "Wi-Fi wachtwoord voor $1: " PASS; echo
{
  echo "#pragma once"
  printf '#define WIFI_SSID "%s"\n' "$1"
  printf '#define WIFI_PASS "%s"\n' "$PASS"
  printf '#define SSH_HOST "%s"\n' "$2"
  printf '#define SSH_USER "%s"\n' "$3"
  printf '#define SSH_HOST_FP "%s"  // SHA256 of host key (base64, no padding); empty = accept and print\n' "${4:-}"
  printf '#define SSH_CMD "%s"  // command to run instead of a login shell; empty = shell\n' "${5:-}"
  echo 'static const char SSH_KEY[] ='
  sed 's/.*/  "&\\n"/' keys/cyd_ed25519
  echo ';'
} > src/secrets.h
chmod 600 src/secrets.h
echo "src/secrets.h geschreven"
