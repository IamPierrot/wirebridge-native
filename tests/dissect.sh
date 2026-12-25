#!/bin/sh
set -eu
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export HOME="$work" XDG_CONFIG_HOME="$work" XDG_DATA_HOME="$work" XDG_CACHE_HOME="$work"
plugins=$(tshark -G folders | sed -n 's/^Personal Plugins:[[:space:]]*//p')
case "$plugins" in "$work"/*) ;; *) exit 1 ;; esac
mkdir -p "$plugins/epan"
cp "$1" "$plugins/epan/"
if [ "$#" = 2 ]; then cp "$2" "$plugins/epan/"; fi
printf '000000  43 2a\n\n000000  41 31\n' | text2pcap -q -u 51000,49010 - "$work/test.pcapng"
fields() {
    tshark -2 -r "$work/test.pcapng" -Y "$1" -T fields -e frame.number -e "$2" -E separator=,
}
test "$(fields wbc wbc.code)" = 1,42
if [ "$#" = 2 ]; then test "$(fields wba wba.value)" = 2,1; fi
