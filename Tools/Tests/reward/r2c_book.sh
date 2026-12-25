#!/bin/bash
# R2 recheck item 2/5: the Wish Book states and the HUD bank line at one window size. Run after piew 2 <w> <h> with
# a fresh test company (CompanyNew 2 ...: the bobblehead COMING SOON) and MissionStart cargo hangar.
# bash r2c_book.sh <tag, e.g. 1280>. Shots: Saved/Shots/RewardR2c/i2_<tag>_*.png and i5_<tag>_*.png
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
T=$1
open_host() { r2py "r2.shown('server','pre')"; sleep 0.3; grep -a "\[R2\] SHOWN pre" $LOG | tail -1 | grep -q True || { py "d.look_at('server',(520,80,105),keep=True)"; sleep 0.5; py "d.key('server','E',0.15)"; sleep 1.2; }; }
close_host() { r2py "r2.book('server','Close')"; sleep 0.8; }
py "d._lookers.clear(); d.teleport('server',440,70); d.teleport('client',466,-40)"; sleep 1
py "d.look_at('server',(520,80,105),keep=True); d.look_at('client',(520,80,105),keep=True)"; sleep 0.8
$B "server|CompanyBank 1000"; $B "server|CompanyTake DECOR_LavaLamp"; sleep 0.8
r2c i5_${T}_bank_plus
open_host; r2c i2_${T}_soon
r2py "r2.book('server','Next')"; sleep 0.8; r2c i2_${T}_lamp
$B "server|CompanyBank -100"; sleep 1.2; r2c i2_${T}_credithold
close_host; r2c i5_${T}_bank_debt
$B "server|CompanyBank 1000"; $B "server|CompanyGive DECOR_LavaLamp"; sleep 0.8
open_host; r2py "r2.book('server','Next')"; sleep 0.8; r2c i2_${T}_sold
close_host; $B "server|CompanyTake DECOR_LavaLamp"; sleep 0.8
M=$(mark); $B "client|WishBookOrder DECOR_LavaLamp"; sleep 1.5
open_host; r2c i2_${T}_pending
since $M "WishBook|Order|order" | cut -c30-260 | head -8
$B "server|WishBookCancel"; sleep 0.8; close_host
