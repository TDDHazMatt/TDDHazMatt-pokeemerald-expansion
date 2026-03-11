@ Local IDs for the 16 overworld ranch Pokemon (8 pens × 2 mons)
.set LOCALID_RANCH_MON_0,  1
.set LOCALID_RANCH_MON_1,  2
.set LOCALID_RANCH_MON_2,  3
.set LOCALID_RANCH_MON_3,  4
.set LOCALID_RANCH_MON_4,  5
.set LOCALID_RANCH_MON_5,  6
.set LOCALID_RANCH_MON_6,  7
.set LOCALID_RANCH_MON_7,  8
.set LOCALID_TOUR_GUIDE, 25

RanchEntrance_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, RanchEntrance_OnTransition
	.byte 0

RanchEntrance_OnTransition:
	special RanchSetupOverworldMons
	@ Ensure Management Center tour guide starts hidden until overview is done
	goto_if_unset FLAG_RANCH_TOUR_COMPLETED, RanchEntrance_EventScript_HideMgmtGuide
	end

RanchEntrance_EventScript_HideMgmtGuide:
	setflag FLAG_HIDE_MGMT_CENTER_TOUR_GUIDE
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

@ ──────────────────────────────────────────────
@ Tour Guide NPC - Trigger-based Overview
@ ──────────────────────────────────────────────

@ Trigger at (10,7) - NPC is directly below, just face up
RanchEntrance_EventScript_OverviewTrigger::
	lockall
	applymovement LOCALID_TOUR_GUIDE, Common_Movement_WalkInPlaceFasterUp
	waitmovement 0
	goto RanchEntrance_EventScript_OverviewCommon

@ Trigger at (11,7) - NPC walks right then faces up
RanchEntrance_EventScript_OverviewTriggerRight::
	lockall
	applymovement LOCALID_TOUR_GUIDE, RanchEntrance_Movement_GuideApproachRight
	waitmovement 0
	goto RanchEntrance_EventScript_OverviewCommon

RanchEntrance_Movement_GuideApproachRight:
	walk_right
	walk_in_place_faster_up
	step_end

RanchEntrance_EventScript_OverviewCommon:
	playse SE_PIN
	applymovement LOCALID_TOUR_GUIDE, Common_Movement_ExclamationMark
	waitmovement 0
	applymovement LOCALID_TOUR_GUIDE, Common_Movement_Delay48
	waitmovement 0
	msgbox RanchEntrance_Text_OverviewIntro, MSGBOX_DEFAULT
	msgbox RanchEntrance_Text_OverviewBerryExpert, MSGBOX_DEFAULT
	msgbox RanchEntrance_Text_OverviewManagementCenter, MSGBOX_DEFAULT
	msgbox RanchEntrance_Text_OverviewManagementNPCs, MSGBOX_DEFAULT
	msgbox RanchEntrance_Text_OverviewGatedAreas, MSGBOX_DEFAULT
	msgbox RanchEntrance_Text_OverviewConclusion, MSGBOX_DEFAULT
	closemessage
	delay 4
	@ NPC walks south off screen and is removed
	applymovement LOCALID_TOUR_GUIDE, RanchEntrance_Movement_GuideExitSouth
	waitmovement 0
	removeobject LOCALID_TOUR_GUIDE
	@ Disable trigger and update flags
	setvar VAR_RANCH_OVERVIEW_STATE, 1
	setflag FLAG_RANCH_TOUR_COMPLETED
	setflag FLAG_HIDE_RANCH_ENTRANCE_TOUR_GUIDE
	clearflag FLAG_HIDE_MGMT_CENTER_TOUR_GUIDE
	releaseall
	end

RanchEntrance_Movement_GuideExitSouth:
	walk_in_place_faster_down
	walk_down
	walk_down
	walk_down
	walk_down
	walk_down
	walk_down
	walk_down
	step_end

@ Talk script used by the Management Center copy
RanchEntrance_EventScript_TourGuide::
	lock
	faceplayer
	msgbox RanchEntrance_Text_TourGuideReturnGreeting, MSGBOX_DEFAULT
	closemessage
	dynmultipush RanchEntrance_Text_TourMenuRanchManager, 0
	dynmultipush RanchEntrance_Text_TourMenuUpgradeSpec, 1
	dynmultipush RanchEntrance_Text_TourMenuJobBoard, 2
	dynmultipush RanchEntrance_Text_TourMenuBerryBoard, 3
	dynmultipush RanchEntrance_Text_TourMenuBerryExpert, 4
	dynmultipush RanchEntrance_Text_TourMenuAreas, 5
	dynmultipush RanchEntrance_Text_TourMenuMutations, 6
	dynmultipush RanchEntrance_Text_TourMenuBye, 7
	dynmultistack 0, 0, FALSE, 8, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, RanchEntrance_EventScript_TourTipRanchManager
	case 1, RanchEntrance_EventScript_TourTipUpgradeSpec
	case 2, RanchEntrance_EventScript_TourTipJobBoard
	case 3, RanchEntrance_EventScript_TourTipBerryBoard
	case 4, RanchEntrance_EventScript_TourTipBerryExpert
	case 5, RanchEntrance_EventScript_TourTipAreas
	case 6, RanchEntrance_EventScript_TourTipMutations
	case 7, RanchEntrance_EventScript_TourGuideReturnBye
	case MULTI_B_PRESSED, RanchEntrance_EventScript_TourGuideReturnBye
	end

RanchEntrance_EventScript_TourTipRanchManager::
	msgbox RanchEntrance_Text_TourTipRanchManager, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipUpgradeSpec::
	msgbox RanchEntrance_Text_TourTipUpgradeSpec, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipJobBoard::
	msgbox RanchEntrance_Text_TourTipJobBoard, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipBerryBoard::
	msgbox RanchEntrance_Text_TourTipBerryBoard, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipBerryExpert::
	msgbox RanchEntrance_Text_TourTipBerryExpert, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipAreas::
	msgbox RanchEntrance_Text_TourTipAreas, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourTipMutations::
	msgbox RanchEntrance_Text_TourTipMutations, MSGBOX_DEFAULT
	release
	end

RanchEntrance_EventScript_TourGuideReturnBye::
	msgbox RanchEntrance_Text_TourGuideReturnBye, MSGBOX_DEFAULT
	release
	end

@ ──────────────────────────────────────────────
@ Tour Guide Text Strings
@ ──────────────────────────────────────────────

@ Overview trigger greeting
RanchEntrance_Text_OverviewIntro:
	.string "Hey there! You must be {PLAYER}!\n"
	.string "Your mother told me you'd be\l"
	.string "coming by.\p"
	.string "I'm the caretaker here at\n"
	.string "LITTLEROOT RANCH.\p"
	.string "Let me give you a quick overview\n"
	.string "of how things work around here.$"

@ Overview dialogue pages
RanchEntrance_Text_OverviewBerryExpert:
	.string "See that woman over by the\n"
	.string "BERRY soil plots to the west?\p"
	.string "That's our BERRY growing expert.\n"
	.string "She sells supplies like the\l"
	.string "WAILMER PAIL and various MULCH.\p"
	.string "She can also teach you all about\n"
	.string "advanced BERRY growing techniques\l"
	.string "like watering, mulching, and\l"
	.string "even BERRY mutations!$"

RanchEntrance_Text_OverviewManagementCenter:
	.string "That building just south of here\n"
	.string "is the RANCH MANAGEMENT CENTER.\p"
	.string "It's the heart of the whole\n"
	.string "operation! You'll want to visit\l"
	.string "there often.$"

RanchEntrance_Text_OverviewManagementNPCs:
	.string "Inside the MANAGEMENT CENTER\n"
	.string "you'll find several people.\p"
	.string "The RANCH MANAGER at the front\n"
	.string "desk handles breeding pens.\l"
	.string "You can deposit and withdraw\l"
	.string "POKéMON, collect EGGS, and\l"
	.string "check compatibility.\p"
	.string "The UPGRADE SPECIALIST on the\n"
	.string "right side sells ranch upgrades\l"
	.string "like new pens, trainers, and\l"
	.string "BERRY field expansions.\p"
	.string "There's also a JOB BOARD and a\n"
	.string "BERRY BOARD where you can find\l"
	.string "work and helpful information.$"

RanchEntrance_Text_OverviewGatedAreas:
	.string "You might notice some rubble\n"
	.string "blocking paths around the ranch.\p"
	.string "To the west, there are BERRY\n"
	.string "FIELDS that can be cleared.\p"
	.string "To the south, more ranch land\n"
	.string "connects to the RANCH CENTER.\p"
	.string "And to the east, there's even\n"
	.string "more space to expand into.\p"
	.string "The UPGRADE SPECIALIST inside\n"
	.string "can help you unlock each area\l"
	.string "when you're ready!$"

RanchEntrance_Text_OverviewConclusion:
	.string "And that about covers it!\p"
	.string "This ranch has a lot of potential,\n"
	.string "{PLAYER}.\p"
	.string "With some hard work and a little\n"
	.string "investment, I know you'll turn\l"
	.string "this place into something\l"
	.string "truly special.\p"
	.string "I'll be inside the MANAGEMENT\n"
	.string "CENTER if you need me.\l"
	.string "Come find me any time!$"

@ Management Center dialogue
RanchEntrance_Text_TourGuideReturnGreeting:
	.string "Hey, {PLAYER}! Good to see you\n"
	.string "in the MANAGEMENT CENTER.\p"
	.string "Want to know more about what\n"
	.string "everyone here does?$"

RanchEntrance_Text_TourMenuRanchManager:
	.string "Ranch Manager$"

RanchEntrance_Text_TourMenuUpgradeSpec:
	.string "Upgrade Specialist$"

RanchEntrance_Text_TourMenuJobBoard:
	.string "Job Board$"

RanchEntrance_Text_TourMenuBerryBoard:
	.string "Berry Board$"

RanchEntrance_Text_TourMenuBerryExpert:
	.string "Berry Expert$"

RanchEntrance_Text_TourMenuAreas:
	.string "Ranch Areas$"

RanchEntrance_Text_TourMenuMutations:
	.string "POKéMON Mutations$"

RanchEntrance_Text_TourMenuBye:
	.string "Bye$"

RanchEntrance_Text_TourTipRanchManager:
	.string "The RANCH MANAGER over at the\n"
	.string "front desk is your go-to for\l"
	.string "all things breeding.\p"
	.string "You can deposit POKéMON into\n"
	.string "breeding pens, withdraw them,\l"
	.string "collect EGGS, and check how\l"
	.string "compatible your POKéMON are.\p"
	.string "She keeps things running\n"
	.string "smoothly around here!$"

RanchEntrance_Text_TourTipUpgradeSpec:
	.string "The UPGRADE SPECIALIST on the\n"
	.string "right side of the room can sell\l"
	.string "you ranch expansions.\p"
	.string "New breeding pens, BERRY field\n"
	.string "areas, trainers for your\l"
	.string "POKéMON… he's got it all.\p"
	.string "As you earn more money, come\n"
	.string "back to unlock new areas!$"

RanchEntrance_Text_TourTipJobBoard:
	.string "The JOB BOARD is where you can\n"
	.string "pick up work around the ranch.\p"
	.string "Completing jobs earns you money\n"
	.string "and helps build up the ranch.\p"
	.string "Check it regularly for new\n"
	.string "opportunities!$"

RanchEntrance_Text_TourTipBerryBoard:
	.string "The BERRY BOARD has useful info\n"
	.string "about BERRY growing.\p"
	.string "It can help you keep track of\n"
	.string "what's planted and what you\l"
	.string "might want to grow next.$"

RanchEntrance_Text_TourTipBerryExpert:
	.string "The BERRY expert is outside,\n"
	.string "over by the soil plots to the\l"
	.string "west of the ranch entrance.\p"
	.string "She sells the WAILMER PAIL and\n"
	.string "all types of MULCH. She can\l"
	.string "also teach you about advanced\l"
	.string "growing techniques like\l"
	.string "watering, mulching, and\l"
	.string "BERRY mutations!$"

RanchEntrance_Text_TourTipAreas:
	.string "There are areas blocked by rubble\n"
	.string "to the west, south, and east\l"
	.string "of the ranch entrance.\p"
	.string "Purchase expansions from the\n"
	.string "UPGRADE SPECIALIST here to\l"
	.string "clear them and unlock new\l"
	.string "parts of the ranch!$"

RanchEntrance_Text_TourTipMutations:
	.string "When you breed two POKéMON, the\n"
	.string "offspring is usually the same\l"
	.string "species as the mother.\p"
	.string "But certain combinations of a\n"
	.string "male and female species can\l"
	.string "produce a completely different\l"
	.string "POKéMON! We call those mutations.\p"
	.string "Which mutations are possible\n"
	.string "depends on the specific species\l"
	.string "of both the mother and father.\p"
	.string "PROF. BIRCH added a handy tool\n"
	.string "to your POKéDEX for this!\p"
	.string "Look up a POKéMON, go to the\n"
	.string "EVO tab, then press START\l"
	.string "twice to reach the BREED\l"
	.string "screen.\p"
	.string "It'll show you all the possible\n"
	.string "mutation partners and offspring\l"
	.string "for that POKéMON!$"

RanchEntrance_Text_TourGuideReturnBye:
	.string "Keep up the great work!\n"
	.string "This ranch is counting on you!$"

