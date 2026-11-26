#!/bin/bash
# send steps to gsrv and wait for the result
D=/d/Games/NFS/_work/tools
rm -f $D/res.txt; echo "$@" > $D/cmd.txt
for i in $(seq 1 600); do [ -f $D/res.txt ] && { cat $D/res.txt; echo; exit 0; }; sleep 0.5; done; echo timeout
