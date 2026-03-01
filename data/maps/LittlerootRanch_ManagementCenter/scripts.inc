LittlerootRanch_ManagementCenter_MapScripts::
	.byte 0

@ Pokemon Ranch Management Board NPC
ClientRequest_EventScript_BoardNPC::
	lock
	faceplayer
	msgbox LittlerootRanch_ManagementCenter_Text_WelcomeToRanch, MSGBOX_DEFAULT
LittlerootRanch_ManagementCenter_MainMenu:
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuManagePens, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuCollectEggs, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuCheckStatus, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuExit, 3
	dynmultistack 0, 0, FALSE, 5, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case 1, LittlerootRanch_ManagementCenter_EventScript_CollectAllEggs
	case 2, LittlerootRanch_ManagementCenter_EventScript_CheckStatus
	case 3, LittlerootRanch_ManagementCenter_EventScript_Exit
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_Exit
	end

@ ──────────────────────────────────────────────
@ Pen Selection Menu
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_PenSelect:
	closemessage
	special RanchBuildPenMenu
	dynmultistack 0, 0, FALSE, 8, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_MainMenu
	case 8, LittlerootRanch_ManagementCenter_MainMenu
	@ cases 0-7 fall through: VAR_RESULT = pen index
	setvar VAR_0x8004, 0
	copyvar VAR_0x8004, VAR_RESULT
	special RanchSetActiveSlot
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Per-Pen Sub-Menu
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_PenMenu:
	special RanchGetPenState
	switch VAR_RESULT
	case DAYCARE_NO_MONS, LittlerootRanch_ManagementCenter_EventScript_PenEmpty
	case DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_PenOneMon
	case DAYCARE_TWO_MONS, LittlerootRanch_ManagementCenter_EventScript_PenTwoMons
	case DAYCARE_EGG_WAITING, LittlerootRanch_ManagementCenter_EventScript_PenEggWaiting
	end

@ --- Pen is empty ---
LittlerootRanch_ManagementCenter_EventScript_PenEmpty:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 1
	dynmultistack 0, 0, FALSE, 3, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- One mon in pen ---
LittlerootRanch_ManagementCenter_EventScript_PenOneMon:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 3
	dynmultistack 0, 0, FALSE, 5, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- Two mons, no egg yet ---
LittlerootRanch_ManagementCenter_EventScript_PenTwoMons:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuCompatibility, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 3
	dynmultistack 0, 0, FALSE, 5, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_CheckCompat
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- Egg waiting ---
LittlerootRanch_ManagementCenter_EventScript_PenEggWaiting:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTakeEgg, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 3
	dynmultistack 0, 0, FALSE, 5, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_TakeEgg
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- Train toggle ---
LittlerootRanch_ManagementCenter_EventScript_TrainToggle:
	special RanchGetTrainingState
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_TrainIsOff
	goto LittlerootRanch_ManagementCenter_EventScript_TrainIsOn

LittlerootRanch_ManagementCenter_EventScript_TrainIsOff:
	msgbox LittlerootRanch_ManagementCenter_Text_TrainCurrentlyOff, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	special RanchToggleTraining
	msgbox LittlerootRanch_ManagementCenter_Text_TrainTurnedOn, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_BackToPen

LittlerootRanch_ManagementCenter_EventScript_TrainIsOn:
	msgbox LittlerootRanch_ManagementCenter_Text_TrainCurrentlyOn, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	special RanchToggleTraining
	msgbox LittlerootRanch_ManagementCenter_Text_TrainTurnedOff, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_BackToPen

LittlerootRanch_ManagementCenter_EventScript_BackToPen:
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu

@ ──────────────────────────────────────────────
@ Deposit a Pokemon
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_DepositMon:
	specialvar VAR_RESULT, CountPartyNonEggMons
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_OnlyOneMon
	specialvar VAR_RESULT, CountPartyAliveNonEggMons
	goto_if_eq VAR_RESULT, 2, LittlerootRanch_ManagementCenter_EventScript_OnlyTwoAliveMons
	msgbox LittlerootRanch_ManagementCenter_Text_WhichMonToDeposit, MSGBOX_DEFAULT
	fadescreen FADE_TO_BLACK
	special ChooseSendDaycareMon
	waitstate
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	specialvar VAR_RESULT, CountPartyAliveNonEggMons_IgnoreVar0x8004Slot
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_OnlyOneAliveMon
	specialvar VAR_0x8005, GetSelectedMonNicknameAndSpecies
	waitse
	playmoncry VAR_0x8005, CRY_MODE_NORMAL
	msgbox LittlerootRanch_ManagementCenter_Text_WellLookAfterYourMon, MSGBOX_DEFAULT
	waitmoncry
	special StoreSelectedPokemonInDaycare
	callnative UpdateFollowingPokemon
	incrementgamestat GAME_STAT_USED_DAYCARE
	special RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_OfferSecondDeposit
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_OfferSecondDeposit:
	msgbox LittlerootRanch_ManagementCenter_Text_DepositAnother, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_OnlyOneMon:
	msgbox LittlerootRanch_ManagementCenter_Text_YouOnlyHaveOne, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_OnlyOneAliveMon:
	msgbox LittlerootRanch_ManagementCenter_Text_WhatWillYouBattleWith, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_OnlyTwoAliveMons:
	msgbox LittlerootRanch_ManagementCenter_Text_YoullBeLeftWithJustOne, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Withdraw a Pokemon
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_WithdrawMon:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, LittlerootRanch_ManagementCenter_EventScript_PartyFull
	special RanchGetPenState
	setvar VAR_0x8004, 0
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_CostPrompt
	special ShowDaycareLevelMenu
	waitstate
	copyvar VAR_0x8004, VAR_RESULT
	goto_if_eq VAR_RESULT, DAYCARE_EXITED_LEVEL_MENU, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	goto LittlerootRanch_ManagementCenter_EventScript_CostPrompt
	end

LittlerootRanch_ManagementCenter_EventScript_CostPrompt:
	special GetDaycareCost
	goto_if_eq VAR_0x8005, 0, LittlerootRanch_ManagementCenter_EventScript_FreeWithdraw
	msgbox LittlerootRanch_ManagementCenter_Text_ItWillCostX, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, LittlerootRanch_ManagementCenter_EventScript_CheckEnoughMoney
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_FreeWithdraw:
	msgbox LittlerootRanch_ManagementCenter_Text_TakeBackFree, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, LittlerootRanch_ManagementCenter_EventScript_DoWithdrawFree
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_DoWithdrawFree:
	specialvar VAR_RESULT, TakePokemonFromDaycare
	msgbox LittlerootRanch_ManagementCenter_Text_HeresYourMon, MSGBOX_DEFAULT
	playmoncry VAR_RESULT, CRY_MODE_NORMAL
	msgbox LittlerootRanch_ManagementCenter_Text_TookBackMon, MSGBOX_DEFAULT
	waitmoncry
	special RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_AskWithdrawOther
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_CheckEnoughMoney:
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_DoWithdraw
	msgbox LittlerootRanch_ManagementCenter_Text_NotEnoughMoney, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_DoWithdraw:
	specialvar VAR_RESULT, TakePokemonFromDaycare
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	msgbox LittlerootRanch_ManagementCenter_Text_HeresYourMon, MSGBOX_DEFAULT
	waitse
	playmoncry VAR_RESULT, CRY_MODE_NORMAL
	msgbox LittlerootRanch_ManagementCenter_Text_TookBackMon, MSGBOX_DEFAULT
	waitmoncry
	special RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_AskWithdrawOther
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_AskWithdrawOther:
	msgbox LittlerootRanch_ManagementCenter_Text_TakeOtherBack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_PartyFull:
	msgbox LittlerootRanch_ManagementCenter_Text_PartyFull, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Take Egg from pen
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_TakeEgg:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_ne VAR_RESULT, PARTY_SIZE, LittlerootRanch_ManagementCenter_EventScript_ReceiveEgg
	msgbox LittlerootRanch_ManagementCenter_Text_PartyFullForEgg, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_ReceiveEgg:
	message LittlerootRanch_ManagementCenter_Text_ReceivedEgg
	playfanfare MUS_LEVEL_UP
	waitfanfare
	waitbuttonpress
	msgbox LittlerootRanch_ManagementCenter_Text_TakeGoodCare, MSGBOX_DEFAULT
	special GiveEggFromDaycare
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Check Compatibility
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_CheckCompat:
	special SetDaycareCompatibilityString
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Collect All Eggs (from all pens)
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_CollectAllEggs:
	special RanchCountPendingEggs
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_NoEggsWaiting
	special RanchCollectAllEggs
	msgbox LittlerootRanch_ManagementCenter_Text_CollectedAllEggs, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_MainMenu
	end

LittlerootRanch_ManagementCenter_EventScript_NoEggsWaiting:
	msgbox LittlerootRanch_ManagementCenter_Text_NoEggsWaiting, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_MainMenu
	end

@ ──────────────────────────────────────────────
@ Check Status (summary of all pens)
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_CheckStatus:
	setvar VAR_0x8005, 0
	setvar VAR_0x8004, 0
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 1
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 1
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 2
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 2
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 3
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 3
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 4
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 4
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 5
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 5
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 6
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 6
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 7
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	setvar VAR_0x8004, 7
	special RanchSetActiveSlot
	special RanchGetPenState
	setvar VAR_0x8006, 8
	buffernumberstring STR_VAR_3, VAR_0x8006
	call LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus
	goto_if_eq VAR_0x8005, 0, LittlerootRanch_ManagementCenter_MainMenu
	closemessage
	msgbox LittlerootRanch_ManagementCenter_Text_StatusDone, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_MainMenu
	end

LittlerootRanch_ManagementCenter_EventScript_ShowPenStatus:
	switch VAR_RESULT
	case DAYCARE_EGG_WAITING, LittlerootRanch_ManagementCenter_EventScript_PenStatusEgg
	case DAYCARE_TWO_MONS, LittlerootRanch_ManagementCenter_EventScript_PenStatusTwo
	case DAYCARE_ONE_MON, LittlerootRanch_ManagementCenter_EventScript_PenStatusOne
	return

LittlerootRanch_ManagementCenter_EventScript_PenStatusEgg:
	addvar VAR_0x8005, 1
	special GetDaycareMonNicknames
	buffernumberstring STR_VAR_3, VAR_0x8006
	msgbox LittlerootRanch_ManagementCenter_Text_StatusEgg, MSGBOX_DEFAULT
	return

LittlerootRanch_ManagementCenter_EventScript_PenStatusTwo:
	addvar VAR_0x8005, 1
	special GetDaycareMonNicknames
	buffernumberstring STR_VAR_3, VAR_0x8006
	msgbox LittlerootRanch_ManagementCenter_Text_StatusTwo, MSGBOX_DEFAULT
	return

LittlerootRanch_ManagementCenter_EventScript_PenStatusOne:
	addvar VAR_0x8005, 1
	special GetDaycareMonNicknames
	buffernumberstring STR_VAR_3, VAR_0x8006
	msgbox LittlerootRanch_ManagementCenter_Text_StatusOne, MSGBOX_DEFAULT
	return

@ ──────────────────────────────────────────────
@ Display levels gained helper
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_DisplayLevelsGained:
	specialvar VAR_RESULT, GetNumLevelsGainedFromDaycare
	call_if_ne VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_ShowLevelGain
	return

LittlerootRanch_ManagementCenter_EventScript_ShowLevelGain:
	msgbox LittlerootRanch_ManagementCenter_Text_GrownXLevels, MSGBOX_DEFAULT
	return

@ ──────────────────────────────────────────────
@ Exit
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_Exit:
	msgbox LittlerootRanch_ManagementCenter_Text_ComeAgain, MSGBOX_DEFAULT
	release
	end

@ ──────────────────────────────────────────────
@ Sign Event
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_PokeblockSign::
	msgbox LittlerootRanch_ManagementCenter_Text_PokeblockSign, MSGBOX_SIGN
	end

@ ==============================================
@ Strings - Menu
@ ==============================================
LittlerootRanch_ManagementCenter_Text_WelcomeToRanch:
	.string "Welcome to LITTLEROOT RANCH!\p"
	.string "We care for your POKéMON across\n"
	.string "eight spacious breeding pens.\p"
	.string "How can I help you today?$"

LittlerootRanch_ManagementCenter_Text_MenuManagePens:
	.string "Manage Pens$"

LittlerootRanch_ManagementCenter_Text_MenuCollectEggs:
	.string "Collect Eggs$"

LittlerootRanch_ManagementCenter_Text_MenuCheckStatus:
	.string "Check Status$"

LittlerootRanch_ManagementCenter_Text_MenuExit:
	.string "Exit$"

LittlerootRanch_ManagementCenter_Text_MenuDeposit:
	.string "Deposit POKéMON$"

LittlerootRanch_ManagementCenter_Text_MenuWithdraw:
	.string "Withdraw POKéMON$"

LittlerootRanch_ManagementCenter_Text_MenuCompatibility:
	.string "Check Compatibility$"

LittlerootRanch_ManagementCenter_Text_MenuTakeEgg:
	.string "Take EGG$"

LittlerootRanch_ManagementCenter_Text_MenuTrain:
	.string "Train PKMN$"

LittlerootRanch_ManagementCenter_Text_MenuBack:
	.string "Back$"

@ ==============================================
@ Strings - Pen Names
@ ==============================================
LittlerootRanch_ManagementCenter_Text_Pen1:
	.string "Pen 1$"

LittlerootRanch_ManagementCenter_Text_Pen2:
	.string "Pen 2$"

LittlerootRanch_ManagementCenter_Text_Pen3:
	.string "Pen 3$"

LittlerootRanch_ManagementCenter_Text_Pen4:
	.string "Pen 4$"

LittlerootRanch_ManagementCenter_Text_Pen5:
	.string "Pen 5$"

LittlerootRanch_ManagementCenter_Text_Pen6:
	.string "Pen 6$"

LittlerootRanch_ManagementCenter_Text_Pen7:
	.string "Pen 7$"

LittlerootRanch_ManagementCenter_Text_Pen8:
	.string "Pen 8$"

LittlerootRanch_ManagementCenter_Text_WhichPen:
	.string "Which pen would you like to manage?$"

@ ==============================================
@ Strings - Pen Status Messages
@ ==============================================
LittlerootRanch_ManagementCenter_Text_PenIsEmpty:
	.string "This pen is empty.\n"
	.string "Would you like to deposit a POKéMON?$"

LittlerootRanch_ManagementCenter_Text_PenHasOneMon:
	.string "Your {STR_VAR_1} is doing well\n"
	.string "in this pen.$"

LittlerootRanch_ManagementCenter_Text_PenHasTwoMons:
	.string "Your {STR_VAR_1} and {STR_VAR_2}\n"
	.string "are doing fine in this pen.$"

LittlerootRanch_ManagementCenter_Text_EggWaiting:
	.string "Oh! An EGG was found in this pen!\p"
	.string "Your {STR_VAR_1} and {STR_VAR_2}\n"
	.string "had an EGG!$"

@ ==============================================
@ Strings - Deposit
@ ==============================================
LittlerootRanch_ManagementCenter_Text_WhichMonToDeposit:
	.string "Which POKéMON should we look\n"
	.string "after?$"

LittlerootRanch_ManagementCenter_Text_WellLookAfterYourMon:
	.string "We'll look after your {STR_VAR_1}\n"
	.string "for a while.\p"
	.string "Come back for it later.$"

LittlerootRanch_ManagementCenter_Text_DepositAnother:
	.string "This pen can hold one more.\n"
	.string "Would you like to deposit another?$"

LittlerootRanch_ManagementCenter_Text_YouOnlyHaveOne:
	.string "Oh? You only have one POKéMON.\n"
	.string "Come back another time.$"

LittlerootRanch_ManagementCenter_Text_WhatWillYouBattleWith:
	.string "If you leave that POKéMON here,\n"
	.string "what will you battle with?\p"
	.string "Come back another time.$"

LittlerootRanch_ManagementCenter_Text_YoullBeLeftWithJustOne:
	.string "If you leave that POKéMON here,\n"
	.string "you'll only have one left.\p"
	.string "You should catch some more first.$"

@ ==============================================
@ Strings - Withdraw
@ ==============================================
LittlerootRanch_ManagementCenter_Text_ItWillCostX:
	.string "If you want your {STR_VAR_1} back,\n"
	.string "it will cost ¥{STR_VAR_2}.$"

LittlerootRanch_ManagementCenter_Text_TakeBackFree:
	.string "Take your {STR_VAR_1} back?$"

LittlerootRanch_ManagementCenter_Text_NotEnoughMoney:
	.string "You don't have enough money...$"

LittlerootRanch_ManagementCenter_Text_HeresYourMon:
	.string "Here's your POKéMON!$"

LittlerootRanch_ManagementCenter_Text_TookBackMon:
	.string "{PLAYER} took back {STR_VAR_1}\n"
	.string "from the RANCH.$"

LittlerootRanch_ManagementCenter_Text_TakeOtherBack:
	.string "Take the other one back too?$"

LittlerootRanch_ManagementCenter_Text_PartyFull:
	.string "Your team is full.\n"
	.string "Make some room first.$"

@ ==============================================
@ Strings - Egg
@ ==============================================
LittlerootRanch_ManagementCenter_Text_ReceivedEgg:
	.string "{PLAYER} received the EGG\n"
	.string "from the RANCH.$"

LittlerootRanch_ManagementCenter_Text_TakeGoodCare:
	.string "Take good care of it!$"

LittlerootRanch_ManagementCenter_Text_PartyFullForEgg:
	.string "You have no room for the EGG...\n"
	.string "Come back when you've made room.$"

LittlerootRanch_ManagementCenter_Text_CollectedAllEggs:
	.string "All ready EGGs have been\n"
	.string "collected. Take good care!$"

LittlerootRanch_ManagementCenter_Text_NoEggsWaiting:
	.string "There are no EGGs waiting\n"
	.string "at the moment.$"

@ ==============================================
@ Strings - Compatibility / Levels
@ ==============================================
LittlerootRanch_ManagementCenter_Text_GrownXLevels:
	.string "Your {STR_VAR_1} has grown\n"
	.string "by {STR_VAR_2} levels.$"

@ ==============================================
@ Strings - Check Status
@ ==============================================
LittlerootRanch_ManagementCenter_Text_StatusEgg:
	.string "Pen {STR_VAR_3}: {STR_VAR_1} & {STR_VAR_2}\n"
	.string "- EGG waiting!$"

LittlerootRanch_ManagementCenter_Text_StatusTwo:
	.string "Pen {STR_VAR_3}: {STR_VAR_1} & {STR_VAR_2}$"

LittlerootRanch_ManagementCenter_Text_StatusOne:
	.string "Pen {STR_VAR_3}: {STR_VAR_1}$"

LittlerootRanch_ManagementCenter_Text_StatusDone:
	.string "That's all for now.$"

@ ==============================================
@ Strings - General
@ ==============================================
LittlerootRanch_ManagementCenter_Text_ComeAgain:
	.string "Come see us again!$"

@ ==============================================
@ Strings - Training
@ ==============================================
LittlerootRanch_ManagementCenter_Text_TrainCurrentlyOff:
	.string "Training is OFF for this pen.\n"
	.string "Turn it on?$"

LittlerootRanch_ManagementCenter_Text_TrainCurrentlyOn:
	.string "Training is ON for this pen.\n"
	.string "Turn it off?$"

LittlerootRanch_ManagementCenter_Text_TrainTurnedOn:
	.string "Training turned ON!\n"
	.string "POKéMON will now gain EXP.$"

LittlerootRanch_ManagementCenter_Text_TrainTurnedOff:
	.string "Training turned OFF.\n"
	.string "POKéMON will not gain EXP.$"

LittlerootRanch_ManagementCenter_Text_PokeblockSign:
	.string "LITTLEROOT RANCH\n"
	.string "Where your POKéMON are family.$"
