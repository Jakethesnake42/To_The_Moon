#!/bin/bash
# Run a Python file in the editor through the bridge and print the new outbox lines: bridge_runpy.sh script.py [timeout_s].
OB=/c/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/outbox.txt
IN=/c/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/inbox.txt
P=$(cygpath -m "$1"); T=${2:-60}
n=$(wc -l < $OB)
echo "@py|p='$P'; exec(compile(open(p).read(), p, 'exec'), {'unreal': unreal, 'out': out})" > $IN.tmp && mv $IN.tmp $IN
for i in $(seq 1 $((T*2))); do sleep 0.5; if tail -n +$((n+1)) $OB | grep -q -e "py ok: p='$P'" -e "ERROR on '@py|p='$P'"; then break; fi; done
tail -n +$((n+1)) $OB
