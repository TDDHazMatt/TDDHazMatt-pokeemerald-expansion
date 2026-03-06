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

@ Berry Expert NPC
RanchEntrance_EventScript_BerryExpert::
	lock
	faceplayer
	msgbox RanchEntrance_Text_BerryExpertGreeting, MSGBOX_DEFAULT
RanchEntrance_EventScript_BerryExpertMenu::
	message RanchEntrance_Text_BerryExpertAsk
	waitmessage
	multichoice 0, 0, MULTI_BERRY_EXPERT, FALSE
	switch VAR_RESULT
	case 0, RanchEntrance_EventScript_BerryExpertShop
	case 1, RanchEntrance_EventScript_ExplainWatering
	case 2, RanchEntrance_EventScript_ExplainMulch
	case 3, RanchEntrance_EventScript_ExplainWeeds
	case 4, RanchEntrance_EventScript_ExplainPests
	case 5, RanchEntrance_EventScript_ExplainMutations
	case 6, RanchEntrance_EventScript_BerryExpertBye
	case MULTI_B_PRESSED, RanchEntrance_EventScript_BerryExpertBye
	end

RanchEntrance_EventScript_BerryExpertShop::
	message RanchEntrance_Text_BerryExpertShopIntro
	waitmessage
	pokemart RanchEntrance_Pokemart_BerrySupplies
	msgbox RanchEntrance_Text_BerryExpertShopBye, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

	.align 2
RanchEntrance_Pokemart_BerrySupplies:
	.2byte ITEM_WAILMER_PAIL
	.2byte ITEM_GROWTH_MULCH
	.2byte ITEM_DAMP_MULCH
	.2byte ITEM_STABLE_MULCH
	.2byte ITEM_GOOEY_MULCH
	.2byte ITEM_RICH_MULCH
	.2byte ITEM_SURPRISE_MULCH
	.2byte ITEM_BOOST_MULCH
	.2byte ITEM_AMAZE_MULCH
	pokemartlistend

RanchEntrance_EventScript_ExplainWatering::
	msgbox RanchEntrance_Text_ExplainWatering, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

RanchEntrance_EventScript_ExplainMulch::
	msgbox RanchEntrance_Text_ExplainMulch, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

RanchEntrance_EventScript_ExplainWeeds::
	msgbox RanchEntrance_Text_ExplainWeeds, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

RanchEntrance_EventScript_ExplainPests::
	msgbox RanchEntrance_Text_ExplainPests, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

RanchEntrance_EventScript_ExplainMutations::
	msgbox RanchEntrance_Text_ExplainMutations, MSGBOX_DEFAULT
	goto RanchEntrance_EventScript_BerryExpertMenu
	end

RanchEntrance_EventScript_BerryExpertBye::
	msgbox RanchEntrance_Text_BerryExpertBye, MSGBOX_DEFAULT
	release
	end

@ Strings
RanchEntrance_Text_BerryExpertGreeting:
	.string "Oh, hello there! I'm a BERRY\n"
	.string "growing expert.\p"
	.string "I can sell you supplies or teach\n"
	.string "you about advanced techniques!$"

RanchEntrance_Text_BerryExpertAsk:
	.string "What would you like to know about?$"

RanchEntrance_Text_BerryExpertShopIntro:
	.string "Take a look at my supplies!$"

RanchEntrance_Text_BerryExpertShopBye:
	.string "Use those well, and your BERRIES\n"
	.string "will thrive!$"

RanchEntrance_Text_ExplainWatering:
	.string "BERRY plants need to stay moist!\p"
	.string "The soil dries out over time, so\n"
	.string "you'll need to water regularly\l"
	.string "with a WAILMER PAIL.\p"
	.string "If the soil dries out completely,\n"
	.string "your yield will decrease.\p"
	.string "You can water at any time to\n"
	.string "keep the soil healthy!$"

RanchEntrance_Text_ExplainMulch:
	.string "MULCH is fertilizer you spread\n"
	.string "on soil before planting.\p"
	.string "GROWTH MULCH makes BERRIES grow\n"
	.string "faster, but dries soil quickly.\p"
	.string "DAMP MULCH keeps soil moist\n"
	.string "longer, but slows growth.\p"
	.string "STABLE MULCH makes ripe BERRIES\n"
	.string "last longer before falling off.\p"
	.string "GOOEY MULCH lets the plant\n"
	.string "regrow more times.\p"
	.string "RICH MULCH boosts your BERRY\n"
	.string "yield at harvest.\p"
	.string "SURPRISE MULCH and AMAZE MULCH\n"
	.string "can trigger rare mutations when\l"
	.string "BERRIES are planted side by side!\p"
	.string "BOOST MULCH and AMAZE MULCH\n"
	.string "also improve moisture stability.$"

RanchEntrance_Text_ExplainWeeds:
	.string "Watch out for weeds!\p"
	.string "They can sprout around your\n"
	.string "BERRY plants as they grow.\p"
	.string "When you check on your plant,\n"
	.string "you'll be asked to pull them.\p"
	.string "Pull weeds promptly, and your\n"
	.string "plants will reward you with a\l"
	.string "better BERRY yield!$"

RanchEntrance_Text_ExplainPests:
	.string "POKéMON pests are attracted\n"
	.string "to growing BERRY plants!\p"
	.string "Different pests appear based\n"
	.string "on the BERRY's color.\p"
	.string "When you find a pest, you'll\n"
	.string "need to battle it to protect\l"
	.string "your crop.\p"
	.string "Chasing off pests also improves\n"
	.string "your BERRY yield!$"

RanchEntrance_Text_ExplainMutations:
	.string "Here's the really exciting part!\p"
	.string "When you plant certain BERRIES\n"
	.string "next to each other, they can\l"
	.string "create a rare MUTATION!\p"
	.string "You'll need SURPRISE MULCH or\n"
	.string "AMAZE MULCH on the soil for a\l"
	.string "mutation to occur.\p"
	.string "If it works, when you harvest\n"
	.string "you'll get a bonus BERRY that\l"
	.string "you can't find anywhere else!\p"
	.string "Try different BERRY combinations\n"
	.string "to discover all the mutations!$"

RanchEntrance_Text_BerryExpertBye:
	.string "Good luck with your garden!\n"
	.string "Happy growing!$"
