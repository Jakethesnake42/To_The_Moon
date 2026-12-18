#!/bin/bash
# F7a: AUTO through the field with the engine Holed from the field entry and never fixed (Economy: Cruise runs
# behind, no late fee). RUN=Cargo|Passenger. Logs the Cruise leg, arrival seconds, and any fee / late lines to the end.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
loadf7a; $B "server|NavFieldGod on"; FIELD=on RUN=${RUN:-Cargo} lcruise; M=$(mark); echo "MARK $M RUN=${RUN:-Cargo}"
sleep 1
since $M "Field\] " | head -3 | cut -c40-200
$B "server|ShipDamage EngineBay Holed"; echo "HOLED at $(date +%T)"
waitlog $M "Arrival distance reached" 200 >/dev/null; sleep 1
$B "server|NavFieldGod off"
since $M "Arrival distance\|Engine capped\|late\|Late\|fee\|Fee\|behind" | grep -av "Bridge\]" | cut -c40-260 | head -20
echo "COUGHS: $(tail -n +$M $LOG | grep -a 'Engine cough #[0-9]* (' | wc -l)"
