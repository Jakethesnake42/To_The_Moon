#!/bin/bash
# F4 round 2 flight 3 (passenger run, Boarding capture, field off, god mode, client pilot on AUTO): NavRock small 0 0 2 x10 (shatter dumps on server and
# client after the first, a capture mid-burst), NavRock medium 0 0 2 (chip), component count after, AUTO toggle key lines,
# AUTO / range knob prompts, one NavRock small 0 0 5 during AUTO recovery after a yaw nudge.
cd $(dirname $0); source f4r2_lib.sh
L=$LOG; FX=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f4_chunkdump.py
CAPBOARD=1 bash f4r2_launch.sh off Passenger
M=$(mark)
$B "server|NavFieldGod on"; py "f4.fx_on('NS_RockShatter', 120)"; sleep 1
for k in 1 2 3 4 5 6 7 8 9 10; do   # not i: f1_lib's waitlog loops on a global i
  m=$(mark); $B "server|NavRock small 0 0 2"; waitlog $m "HIT: " 6 >/dev/null
  if [ $k = 1 ]; then
    n=$(wc -l < $L); $B "server|fx.DumpParticleData 1"; sleep 0.05; $B "server|fx.DumpParticleData 0"
    cap shatter_burst
    n2=$(wc -l < $L); $B "client|fx.DumpParticleData 1"; sleep 0.05; $B "client|fx.DumpParticleData 0"; sleep 1
    echo "== server dump"; python $FX $(cygpath -w $L) $n | head -8
    echo "== client dump"; python $FX $(cygpath -w $L) $n2 | head -8
  else sleep 2.2; fi
done
m=$(mark); $B "server|NavRock medium 0 0 2"; waitlog $m "HIT: " 6 >/dev/null
n=$(wc -l < $L); $B "server|fx.DumpParticleData 1"; sleep 0.05; $B "server|fx.DumpParticleData 0"; sleep 1
echo "== medium dump"; python $FX $(cygpath -w $L) $n | head -4
sleep 4; py "f4.log('FXCOUNT ' + str(sum(1 for nc in unreal.ObjectIterator(unreal.NiagaraComponent) if 'UEDPIE_' in nc.get_path_name() and nc.get_asset() and nc.get_asset().get_name()=='NS_RockShatter')))"
# NavRock aim at 120 m/s: dead ahead 5 s (Nose, light), 9 m right (near miss)
m=$(mark); $B "server|NavRock small 0 0 5"; waitlog $m "HIT: \\|Near miss\\|clean miss" 9 >/dev/null; sleep 1.5
m=$(mark); $B "server|NavRock small 9 0 5"; waitlog $m "HIT: \\|Near miss\\|clean miss" 9 >/dev/null; sleep 1.5
# AUTO toggle: key lines back for 6 s
m=$(mark); py "p.use('client','FD_AutoButton')"; sleep 1.2; cap auto_toggle_t1; sleep 6.5; cap auto_toggle_t8
py "p.use('client','FD_AutoButton')"; sleep 1
py "p.aim('client','FD_AutoButton')"; sleep 0.6; cap prompt_auto; py "p.aim('client','FD_RadarKnob')"; sleep 0.6; cap prompt_knob
py "d.set_view('client', -4.0, -90.0)"
# AUTO recovery: host nudges the yoke (AUTO off), then AUTO on and a rock 5 s ahead while it steers back
$B "server|NavInput 0 0.6 0 0.5"; sleep 2.5; $B "server|NavInput off" "server|NavAuto on"; sleep 0.8
m=$(mark); $B "server|NavStatus server" "server|NavRock small 0 0 5"; waitlog $m "HIT: \|Near miss\|clean miss" 9 >/dev/null; sleep 1
since $M "Debug: NavRock\|re-aimed\|HIT: \|Near miss\|FXCOUNT\|FX NS_Rock\|AUTO o\|lane offset\|takes the pilot\|Nav\] .*AUTO" | cut -c30-260
