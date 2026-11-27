#!/bin/sh
# Bind-mount host ttyUSB* and ttyACM* onto /dev. Do not symlink them:
# idf.py opens the path from bubblewrap, and that sandbox bind-mounts
# /host-dev with nodev, so the symlink open returns EACCES. A node on
# the container /dev tmpfs is reached through bwrap --dev-bind. Do not
# open the node: open toggles modem lines and resets the board. Do not
# mknod. The host devtmpfs is mounted at /host-dev.
set -eu

host_dev=${SERIAL_HOST_DEV:-/host-dev}
dev_dir=${SERIAL_DEV_DIR:-/dev}

note() {
  echo "serial-link: $*" >&2
}

is_serial_name() {
  case "$1" in
    ttyUSB*[!0-9]*|ttyACM*[!0-9]*) return 1 ;;
    ttyUSB[0-9]*|ttyACM[0-9]*) return 0 ;;
    *) return 1 ;;
  esac
}

is_mounted() {
  findmnt -n -M "$1" >/dev/null 2>&1
}

mount_node() {
  host=$1
  path=$2
  if is_mounted "$path"; then
    return 0
  fi
  if [ -e "$path" ] || [ -L "$path" ]; then
    rm -f "$path" || return 0
  fi
  if ! : >"$path"; then
    note "create $path failed."
    return 0
  fi
  if mount --bind "$host" "$path"; then
    note "mounted $path"
  else
    rm -f "$path"
    note "mount $path failed."
  fi
}

sync_serial() {
  if [ ! -d "$host_dev" ]; then
    return 1
  fi
  for host in "$host_dev"/ttyUSB* "$host_dev"/ttyACM*; do
    [ -c "$host" ] || continue
    name=${host##*/}
    is_serial_name "$name" || continue
    mount_node "$host" "$dev_dir/$name"
  done
  for path in "$dev_dir"/ttyUSB* "$dev_dir"/ttyACM*; do
    [ -e "$path" ] || [ -L "$path" ] || continue
    name=${path##*/}
    is_serial_name "$name" || continue
    if [ -c "$host_dev/$name" ]; then
      continue
    fi
    if is_mounted "$path"; then
      umount "$path" || true
    fi
    rm -f "$path"
    note "removed $path"
  done
}

loop() {
  while true; do
    sync_serial || true
    sleep 1
  done
}

start() {
  if [ "$(id -u)" -ne 0 ]; then
    echo "serial-link: start must run as root" >&2
    exit 1
  fi
  if [ -f /run/serial-link.pid ]; then
    pid=$(cat /run/serial-link.pid)
    if kill -0 "$pid" 2>/dev/null; then
      exit 0
    fi
  fi
  setsid "$0" loop >/run/serial-link.log 2>&1 </dev/null &
  echo $! > /run/serial-link.pid
}

case "${1:-}" in
  start) start ;;
  once) sync_serial ;;
  loop) loop ;;
  *)
    echo "usage: serial-link.sh start|once|loop" >&2
    exit 1
    ;;
esac
