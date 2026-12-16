#!/bin/bash
# Queue lines ("server|Cmd", "client|Cmd", "@py|code") for the PIE console bridge; waits until the previous batch is taken.
IN=/c/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/inbox.txt
for i in $(seq 1 50); do [ -s $IN ] || break; sleep 0.02; done
printf '%s\n' "$@" >> $IN.tmp && mv $IN.tmp $IN
