@ Local IDs for the 16 overworld ranch Pokemon (8 pens × 2 mons)
.set LOCALID_RANCH_MON_0,  1
.set LOCALID_RANCH_MON_1,  2
.set LOCALID_RANCH_MON_2,  3
.set LOCALID_RANCH_MON_3,  4
.set LOCALID_RANCH_MON_4,  5
.set LOCALID_RANCH_MON_5,  6
.set LOCALID_RANCH_MON_6,  7
.set LOCALID_RANCH_MON_7,  8
.set LOCALID_RANCH_MON_8,  9
.set LOCALID_RANCH_MON_9,  10
.set LOCALID_RANCH_MON_10, 11
.set LOCALID_RANCH_MON_11, 12
.set LOCALID_RANCH_MON_12, 13
.set LOCALID_RANCH_MON_13, 14
.set LOCALID_RANCH_MON_14, 15
.set LOCALID_RANCH_MON_15, 16

RanchEntrance_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, RanchEntrance_OnTransition
	.byte 0

RanchEntrance_OnTransition:
	special RanchSetupOverworldMons
	end
