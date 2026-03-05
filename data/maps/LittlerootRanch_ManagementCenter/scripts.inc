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
	special RanchHasDiffuser
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_PenEmpty_Diffuser
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 1
	dynmultistack 0, 0, FALSE, 3, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

LittlerootRanch_ManagementCenter_EventScript_PenEmpty_Diffuser:
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuIncense, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_ManageIncense
	case 2, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- One mon in pen ---
LittlerootRanch_ManagementCenter_EventScript_PenOneMon:
	closemessage
	special RanchHasTrainer
	copyvar VAR_0x8006, VAR_RESULT
	special RanchHasDiffuser
	copyvar VAR_0x8007, VAR_RESULT
	goto_if_eq VAR_0x8006, 0, LittlerootRanch_ManagementCenter_EventScript_PenOneMon_NoTrain
	goto_if_eq VAR_0x8007, 1, LittlerootRanch_ManagementCenter_EventScript_PenOneMon_TrainDiffuser
	goto LittlerootRanch_ManagementCenter_EventScript_PenOneMon_Train

LittlerootRanch_ManagementCenter_EventScript_PenOneMon_NoTrain:
	goto_if_eq VAR_0x8007, 1, LittlerootRanch_ManagementCenter_EventScript_PenOneMon_Diffuser
	@ No trainer, no diffuser — Deposit / Withdraw / Back
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

LittlerootRanch_ManagementCenter_EventScript_PenOneMon_Train:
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

LittlerootRanch_ManagementCenter_EventScript_PenOneMon_Diffuser:
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuIncense, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 3
	dynmultistack 0, 0, FALSE, 5, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_ManageIncense
	case 3, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

LittlerootRanch_ManagementCenter_EventScript_PenOneMon_TrainDiffuser:
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDeposit, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuIncense, 3
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 4
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_ManageIncense
	case 4, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- Two mons, no egg yet ---
LittlerootRanch_ManagementCenter_EventScript_PenTwoMons:
	closemessage
	@ Always push Withdraw and Compatibility
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuCompatibility, 1
	@ Conditionally push Train
	special RanchHasTrainer
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipTrain
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipTrain:
	@ Conditionally push Incense
	special RanchHasDiffuser
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipIncense
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuIncense, 3
LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipIncense:
	@ Conditionally push Assistant
	special RanchGetAssistantInfo
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipAssistant
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuAssistant, 4
LittlerootRanch_ManagementCenter_EventScript_PenTwoMons_SkipAssistant:
	@ Always push Back
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 5
	dynmultistack 0, 0, FALSE, 7, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 1, LittlerootRanch_ManagementCenter_EventScript_CheckCompat
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_ManageIncense
	case 4, LittlerootRanch_ManagementCenter_EventScript_AssistantMenu
	case 5, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenSelect
	end

@ --- Egg waiting ---
LittlerootRanch_ManagementCenter_EventScript_PenEggWaiting:
	closemessage
	@ Always push TakeEgg and Withdraw
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTakeEgg, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdraw, 1
	@ Conditionally push Train
	special RanchHasTrainer
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipTrain
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuTrain, 2
LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipTrain:
	@ Conditionally push Incense
	special RanchHasDiffuser
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipIncense
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuIncense, 3
LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipIncense:
	@ Conditionally push Assistant
	special RanchGetAssistantInfo
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipAssistant
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuAssistant, 4
LittlerootRanch_ManagementCenter_EventScript_PenEgg_SkipAssistant:
	@ Always push Back
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 5
	dynmultistack 0, 0, FALSE, 7, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_TakeEgg
	case 1, LittlerootRanch_ManagementCenter_EventScript_WithdrawMon
	case 2, LittlerootRanch_ManagementCenter_EventScript_TrainToggle
	case 3, LittlerootRanch_ManagementCenter_EventScript_ManageIncense
	case 4, LittlerootRanch_ManagementCenter_EventScript_AssistantMenu
	case 5, LittlerootRanch_ManagementCenter_EventScript_PenSelect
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
@ Pokemon Assistant (3rd mon slot)
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_AssistantMenu:
	special RanchGetAssistantInfo
	switch VAR_RESULT
	case 1, LittlerootRanch_ManagementCenter_EventScript_AssistantEmpty
	case 2, LittlerootRanch_ManagementCenter_EventScript_AssistantOccupied
	@ 0 = not available (shouldn't reach here)
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_AssistantEmpty:
	msgbox LittlerootRanch_ManagementCenter_Text_AssistantSlotEmpty, MSGBOX_DEFAULT
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuDepositAssistant, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 1
	dynmultistack 0, 0, FALSE, 3, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_DepositAssistant
	case 1, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_AssistantOccupied:
	@ STR_VAR_1 has the assistant's nickname from RanchGetAssistantInfo
	msgbox LittlerootRanch_ManagementCenter_Text_AssistantIs, MSGBOX_DEFAULT
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuWithdrawAssistant, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuSwapAssistant, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_WithdrawAssistant
	case 1, LittlerootRanch_ManagementCenter_EventScript_SwapAssistant
	case 2, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_DepositAssistant:
	specialvar VAR_RESULT, CountPartyNonEggMons
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_OnlyOneMon
	specialvar VAR_RESULT, CountPartyAliveNonEggMons
	goto_if_eq VAR_RESULT, 2, LittlerootRanch_ManagementCenter_EventScript_OnlyTwoAliveMons
	msgbox LittlerootRanch_ManagementCenter_Text_WhichMonAssistant, MSGBOX_DEFAULT
	fadescreen FADE_TO_BLACK
	special ChooseSendDaycareMon
	waitstate
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, LittlerootRanch_ManagementCenter_EventScript_PenMenu
	specialvar VAR_RESULT, CountPartyAliveNonEggMons_IgnoreVar0x8004Slot
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_OnlyOneAliveMon
	special RanchStoreAssistant
	callnative UpdateFollowingPokemon
	waitse
	msgbox LittlerootRanch_ManagementCenter_Text_AssistantDeposited, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_WithdrawAssistant:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, LittlerootRanch_ManagementCenter_EventScript_PartyFull
	special RanchRemoveAssistant
	@ STR_VAR_1 has nickname, VAR_RESULT has species
	waitse
	playmoncry VAR_RESULT, CRY_MODE_NORMAL
	msgbox LittlerootRanch_ManagementCenter_Text_AssistantWithdrawn, MSGBOX_DEFAULT
	waitmoncry
	goto LittlerootRanch_ManagementCenter_EventScript_PenMenu
	end

LittlerootRanch_ManagementCenter_EventScript_SwapAssistant:
	@ First withdraw the current assistant
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, LittlerootRanch_ManagementCenter_EventScript_PartyFull
	special RanchRemoveAssistant
	msgbox LittlerootRanch_ManagementCenter_Text_AssistantReturned, MSGBOX_DEFAULT
	@ Then deposit a new one
	goto LittlerootRanch_ManagementCenter_EventScript_DepositAssistant
	end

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

@ ──────────────────────────────────────────────
@ Upgrade NPC
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_UpgradeNPC::
	lock
	faceplayer
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeGreeting, MSGBOX_DEFAULT

LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu:
	@ Build menu dynamically — hide maxed-out upgrades
	@ VAR_0x8006 tracks the next menu id
	closemessage
	setvar VAR_0x8006, 0

	@ "Add a Pen" — if pens < 8
	goto_if_ge VAR_RANCH_PENS_UNLOCKED, 8, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipPen
	goto_if_eq VAR_RANCH_PENS_UNLOCKED, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeShowPen
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeShowPen

LittlerootRanch_ManagementCenter_EventScript_UpgradeShowPen:
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeAddPen, 0
	@ Mark that option ID 0 = pen
	setvar VAR_0x8006, 1
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckTrainer

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipPen:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckTrainer

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckTrainer:
	@ "Hire a Trainer" — if trainers < pens unlocked (can only train pens you have)
	@ For simplicity: trainers < 8
	goto_if_ge VAR_RANCH_TRAINERS_HIRED, 8, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipTrainer
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeHireTrainer, 1
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckAssistant

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipTrainer:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckAssistant

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckAssistant:
	@ "Add Pokemon Assistant" — if extra mons < 2
	goto_if_ge VAR_RANCH_EXTRA_MONS, 2, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipAssistant
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeAddAssistant, 2
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckDiffuser

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipAssistant:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckDiffuser

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckDiffuser:
	@ "Incense Diffuser" — if diffusers < 8
	goto_if_ge VAR_RANCH_DIFFUSERS_PURCHASED, 8, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipDiffuser
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeAddDiffuser, 3
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckBerryFields

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipDiffuser:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckBerryFields

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckBerryFields:
	@ "Berry Fields" — if not yet purchased
	goto_if_set FLAG_RANCH_BERRY_FIELDS_PURCHASED, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipBerryFields
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeBerryFields, 4
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchCenter

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipBerryFields:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchCenter

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchCenter:
	@ "Ranch Center" — if not yet purchased
	goto_if_set FLAG_RANCH_CENTER_PURCHASED, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipRanchCenter
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenter, 5
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchEast

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipRanchCenter:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchEast

LittlerootRanch_ManagementCenter_EventScript_UpgradeCheckRanchEast:
	@ "Ranch East" — if not yet purchased
	goto_if_set FLAG_RANCH_EAST_PURCHASED, LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipRanchEast
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeRanchEast, 6
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeFinishMenu

LittlerootRanch_ManagementCenter_EventScript_UpgradeSkipRanchEast:
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeFinishMenu

LittlerootRanch_ManagementCenter_EventScript_UpgradeFinishMenu:
	dynmultipush LittlerootRanch_ManagementCenter_Text_UpgradeNevermind, 7
	dynmultistack 0, 0, FALSE, 8, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_BuyPen
	case 1, LittlerootRanch_ManagementCenter_EventScript_BuyTrainer
	case 2, LittlerootRanch_ManagementCenter_EventScript_BuyAssistant
	case 3, LittlerootRanch_ManagementCenter_EventScript_BuyDiffuser
	case 4, LittlerootRanch_ManagementCenter_EventScript_BuyBerryFields
	case 5, LittlerootRanch_ManagementCenter_EventScript_BuyRanchCenter
	case 6, LittlerootRanch_ManagementCenter_EventScript_BuyRanchEast
	case 7, LittlerootRanch_ManagementCenter_EventScript_UpgradeExit
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_UpgradeExit
	end

@ --- Buy a Pen ---
LittlerootRanch_ManagementCenter_EventScript_BuyPen:
	@ Price = 2000 * (current pens unlocked)
	@ If VAR_RANCH_PENS_UNLOCKED == 0, treat as 1, so first purchase = 2000
	copyvar VAR_0x8005, VAR_RANCH_PENS_UNLOCKED
	goto_if_ne VAR_0x8005, 0, LittlerootRanch_ManagementCenter_EventScript_BuyPenCalc
	setvar VAR_0x8005, 1
LittlerootRanch_ManagementCenter_EventScript_BuyPenCalc:
	@ Multiply by 2000: use VAR_0x8006 as scratch
	@ VAR_0x8005 already has the pen count, multiply by 2000
	@ Script math is limited, so use a series of adds
	@ VAR_0x8005 *= 2000 → store result in VAR_0x8005
	@ Actually, we can use the special for this
	@ Let's compute: price = pensUnlocked * 2000
	@ We'll use a loop via C. For now, use a lookup table approach:
	switch VAR_0x8005
	case 1, LittlerootRanch_ManagementCenter_EventScript_PenPrice2000
	case 2, LittlerootRanch_ManagementCenter_EventScript_PenPrice4000
	case 3, LittlerootRanch_ManagementCenter_EventScript_PenPrice6000
	case 4, LittlerootRanch_ManagementCenter_EventScript_PenPrice8000
	case 5, LittlerootRanch_ManagementCenter_EventScript_PenPrice10000
	case 6, LittlerootRanch_ManagementCenter_EventScript_PenPrice12000
	case 7, LittlerootRanch_ManagementCenter_EventScript_PenPrice14000
	end

LittlerootRanch_ManagementCenter_EventScript_PenPrice2000:
	setvar VAR_0x8005, 2000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice4000:
	setvar VAR_0x8005, 4000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice6000:
	setvar VAR_0x8005, 6000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice8000:
	setvar VAR_0x8005, 8000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice10000:
	setvar VAR_0x8005, 10000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice12000:
	setvar VAR_0x8005, 12000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase
LittlerootRanch_ManagementCenter_EventScript_PenPrice14000:
	setvar VAR_0x8005, 14000
	goto LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase

LittlerootRanch_ManagementCenter_EventScript_ConfirmPenPurchase:
	buffernumberstring STR_VAR_1, VAR_0x8005
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradePenCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	@ Increment pens — if 0, set to 2 (already have 1, buying 2nd)
	goto_if_ne VAR_RANCH_PENS_UNLOCKED, 0, LittlerootRanch_ManagementCenter_EventScript_PenIncrement
	setvar VAR_RANCH_PENS_UNLOCKED, 1
LittlerootRanch_ManagementCenter_EventScript_PenIncrement:
	addvar VAR_RANCH_PENS_UNLOCKED, 1
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradePenDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ --- Buy a Trainer ---
LittlerootRanch_ManagementCenter_EventScript_BuyTrainer:
	setvar VAR_0x8005, 1500
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeTrainerCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	addvar VAR_RANCH_TRAINERS_HIRED, 1
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeTrainerDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ --- Buy an Assistant ---
LittlerootRanch_ManagementCenter_EventScript_BuyAssistant:
	setvar VAR_0x8005, 5000
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeAssistantCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	addvar VAR_RANCH_EXTRA_MONS, 1
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeAssistantDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline:
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney:
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeNotEnough, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

LittlerootRanch_ManagementCenter_EventScript_UpgradeExit:
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeBye, MSGBOX_DEFAULT
	release
	end

@ --- Buy Berry Fields ---
LittlerootRanch_ManagementCenter_EventScript_BuyBerryFields:
	setvar VAR_0x8005, 5000
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeBerryFieldsCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	setflag FLAG_RANCH_BERRY_FIELDS_PURCHASED
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeBerryFieldsDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ --- Buy Ranch Center ---
LittlerootRanch_ManagementCenter_EventScript_BuyRanchCenter:
	setvar VAR_0x8005, 5000
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenterCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	setflag FLAG_RANCH_CENTER_PURCHASED
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenterDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ --- Buy Ranch East ---
LittlerootRanch_ManagementCenter_EventScript_BuyRanchEast:
	setvar VAR_0x8005, 5000
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeRanchEastCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	setflag FLAG_RANCH_EAST_PURCHASED
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeRanchEastDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ --- Buy an Incense Diffuser ---
LittlerootRanch_ManagementCenter_EventScript_BuyDiffuser:
	setvar VAR_0x8005, 3000
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeDiffuserCost, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_UpgradeDecline
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_UpgradeNoMoney
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	addvar VAR_RANCH_DIFFUSERS_PURCHASED, 1
	msgbox LittlerootRanch_ManagementCenter_Text_UpgradeDiffuserDone, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_UpgradeMenu

@ ──────────────────────────────────────────────
@ Incense Diffuser Management (from pen sub-menu)
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_ManageIncense:
	special RanchGetInstalledIncense
	goto_if_ne VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_IncenseInstalled
	@ No incense installed
	msgbox LittlerootRanch_ManagementCenter_Text_IncenseEmpty, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	@ Open bag to choose an incense
	goto LittlerootRanch_ManagementCenter_EventScript_ChooseIncense
	end

LittlerootRanch_ManagementCenter_EventScript_IncenseInstalled:
	@ STR_VAR_1 has the incense name
	msgbox LittlerootRanch_ManagementCenter_Text_IncenseCurrently, MSGBOX_DEFAULT
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncenseReplace, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncenseRemove, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_ChooseIncense
	case 1, LittlerootRanch_ManagementCenter_EventScript_DoRemoveIncense
	case 2, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	end

LittlerootRanch_ManagementCenter_EventScript_ChooseIncense:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncLax, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncSea, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncFull, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncLuck, 3
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncOdd, 4
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncPure, 5
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncRock, 6
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncRose, 7
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncWave, 8
	dynmultipush LittlerootRanch_ManagementCenter_Text_IncMutative, 9
	dynmultipush LittlerootRanch_ManagementCenter_Text_MenuBack, 10
	dynmultistack 0, 0, FALSE, 6, TRUE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_InstallLax
	case 1, LittlerootRanch_ManagementCenter_EventScript_InstallSea
	case 2, LittlerootRanch_ManagementCenter_EventScript_InstallFull
	case 3, LittlerootRanch_ManagementCenter_EventScript_InstallLuck
	case 4, LittlerootRanch_ManagementCenter_EventScript_InstallOdd
	case 5, LittlerootRanch_ManagementCenter_EventScript_InstallPure
	case 6, LittlerootRanch_ManagementCenter_EventScript_InstallRock
	case 7, LittlerootRanch_ManagementCenter_EventScript_InstallRose
	case 8, LittlerootRanch_ManagementCenter_EventScript_InstallWave
	case 9, LittlerootRanch_ManagementCenter_EventScript_InstallMutative
	case 10, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	end

LittlerootRanch_ManagementCenter_EventScript_InstallLax:
	setvar VAR_0x8004, ITEM_LAX_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallSea:
	setvar VAR_0x8004, ITEM_SEA_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallFull:
	setvar VAR_0x8004, ITEM_FULL_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallLuck:
	setvar VAR_0x8004, ITEM_LUCK_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallOdd:
	setvar VAR_0x8004, ITEM_ODD_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallPure:
	setvar VAR_0x8004, ITEM_PURE_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallRock:
	setvar VAR_0x8004, ITEM_ROCK_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallRose:
	setvar VAR_0x8004, ITEM_ROSE_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallWave:
	setvar VAR_0x8004, ITEM_WAVE_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense
LittlerootRanch_ManagementCenter_EventScript_InstallMutative:
	setvar VAR_0x8004, ITEM_MUTATIVE_INCENSE
	goto LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense

LittlerootRanch_ManagementCenter_EventScript_DoInstallIncense:
	special RanchInstallIncense
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_IncenseFailedInstall
	msgbox LittlerootRanch_ManagementCenter_Text_IncenseInstallDone, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_BackToPen

LittlerootRanch_ManagementCenter_EventScript_IncenseFailedInstall:
	msgbox LittlerootRanch_ManagementCenter_Text_IncenseFailed, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_BackToPen

LittlerootRanch_ManagementCenter_EventScript_DoRemoveIncense:
	special RanchRemoveIncense
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_BackToPen
	msgbox LittlerootRanch_ManagementCenter_Text_IncenseRemoved, MSGBOX_DEFAULT
	goto LittlerootRanch_ManagementCenter_EventScript_BackToPen

@ ──────────────────────────────────────────────
@ Job Board NPC
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_JobBoardNPC::
	lock
	faceplayer
	special RanchJobBoard_Refresh
	msgbox LittlerootRanch_ManagementCenter_Text_JobGreeting, MSGBOX_DEFAULT

LittlerootRanch_ManagementCenter_EventScript_JobMenu:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobSlot1, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobSlot2, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobSlot3, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobSlot4, 3
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobBack, 4
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_JobViewSlot0
	case 1, LittlerootRanch_ManagementCenter_EventScript_JobViewSlot1
	case 2, LittlerootRanch_ManagementCenter_EventScript_JobViewSlot2
	case 3, LittlerootRanch_ManagementCenter_EventScript_JobViewSlot3
	case 4, LittlerootRanch_ManagementCenter_EventScript_JobExit
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_JobExit
	end

@ --- Set slot and jump to shared handler ---
LittlerootRanch_ManagementCenter_EventScript_JobViewSlot0:
	setvar VAR_0x8004, 0
	setvar VAR_0x8006, 0
	goto LittlerootRanch_ManagementCenter_EventScript_JobViewSlot
LittlerootRanch_ManagementCenter_EventScript_JobViewSlot1:
	setvar VAR_0x8004, 1
	setvar VAR_0x8006, 1
	goto LittlerootRanch_ManagementCenter_EventScript_JobViewSlot
LittlerootRanch_ManagementCenter_EventScript_JobViewSlot2:
	setvar VAR_0x8004, 2
	setvar VAR_0x8006, 2
	goto LittlerootRanch_ManagementCenter_EventScript_JobViewSlot
LittlerootRanch_ManagementCenter_EventScript_JobViewSlot3:
	setvar VAR_0x8004, 3
	setvar VAR_0x8006, 3
	goto LittlerootRanch_ManagementCenter_EventScript_JobViewSlot

LittlerootRanch_ManagementCenter_EventScript_JobViewSlot:
	special RanchJobBoard_GetSlotState
	@ State 0 = empty (fulfilled/collected) → wait until tomorrow
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_JobSlotDeclined
	special RanchJobBoard_BufferRequestInfo
	@ State 3 = declined → wait until tomorrow
	goto_if_eq VAR_RESULT, 3, LittlerootRanch_ManagementCenter_EventScript_JobSlotDeclined
	@ State 2 = complete → auto-collect
	goto_if_eq VAR_RESULT, 2, LittlerootRanch_ManagementCenter_EventScript_JobComplete
	@ Show request details
	msgbox LittlerootRanch_ManagementCenter_Text_JobRequestDetail, MSGBOX_DEFAULT
	closemessage
	@ Deliver / Decline / Back
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobDeliver, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobDecline, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_JobBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_JobDeliverStart
	case 1, LittlerootRanch_ManagementCenter_EventScript_JobDeclineConfirm
	case 2, LittlerootRanch_ManagementCenter_EventScript_JobMenu
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_JobMenu
	end

@ --- Declined slot → wait message ---
LittlerootRanch_ManagementCenter_EventScript_JobSlotDeclined:
	msgbox LittlerootRanch_ManagementCenter_Text_JobSlotPending, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

@ --- Collect reward (request complete) ---
LittlerootRanch_ManagementCenter_EventScript_JobComplete:
	copyvar VAR_0x8004, VAR_0x8006
	special RanchJobBoard_CollectReward
	buffernumberstring STR_VAR_2, VAR_RESULT
	playse SE_SHOP
	msgbox LittlerootRanch_ManagementCenter_Text_JobRewardCollected, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

@ --- Deliver a Pokemon ---
LittlerootRanch_ManagementCenter_EventScript_JobDeliverStart:
	@ Check party has > 1 non-egg mon
	specialvar VAR_RESULT, CountPartyNonEggMons
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_JobCantDeliver
	msgbox LittlerootRanch_ManagementCenter_Text_JobWhichMon, MSGBOX_DEFAULT
	fadescreen FADE_TO_BLACK
	special ChoosePartyMon
	waitstate
	@ VAR_0x8004 now has party selection (or PARTY_SIZE+ if cancelled)
	goto_if_ge VAR_0x8004, PARTY_SIZE, LittlerootRanch_ManagementCenter_EventScript_JobMenu
	@ Save party slot to VAR_0x8005, restore request slot from VAR_0x8006
	copyvar VAR_0x8005, VAR_0x8004
	copyvar VAR_0x8004, VAR_0x8006
	special RanchJobBoard_CheckPartyMon
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_JobBadMon
	@ Match! Deliver it.
	special RanchJobBoard_DeliverMon
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_JobDeliverDone
	@ Still in progress
	msgbox LittlerootRanch_ManagementCenter_Text_JobDelivered, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

LittlerootRanch_ManagementCenter_EventScript_JobDeliverDone:
	msgbox LittlerootRanch_ManagementCenter_Text_JobAllDelivered, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobComplete

LittlerootRanch_ManagementCenter_EventScript_JobBadMon:
	msgbox LittlerootRanch_ManagementCenter_Text_JobWrongMon, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

LittlerootRanch_ManagementCenter_EventScript_JobCantDeliver:
	msgbox LittlerootRanch_ManagementCenter_Text_JobOnlyOneMon, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

@ --- Decline ---
LittlerootRanch_ManagementCenter_EventScript_JobDeclineConfirm:
	msgbox LittlerootRanch_ManagementCenter_Text_JobDeclineAsk, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_JobDeclineNo
	copyvar VAR_0x8004, VAR_0x8006
	special RanchJobBoard_DeclineRequest
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_JobDeclinedNoPay
	buffernumberstring STR_VAR_1, VAR_RESULT
	playse SE_SHOP
	msgbox LittlerootRanch_ManagementCenter_Text_JobDeclinedPartial, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

LittlerootRanch_ManagementCenter_EventScript_JobDeclinedNoPay:
	msgbox LittlerootRanch_ManagementCenter_Text_JobDeclinedDone, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

LittlerootRanch_ManagementCenter_EventScript_JobDeclineNo:
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_JobMenu

@ --- Exit ---
LittlerootRanch_ManagementCenter_EventScript_JobExit:
	msgbox LittlerootRanch_ManagementCenter_Text_JobBye, MSGBOX_DEFAULT
	release
	end

@ ──────────────────────────────────────────────
@ Berry Board NPC
@ ──────────────────────────────────────────────
LittlerootRanch_ManagementCenter_EventScript_BerryBoardNPC::
	lock
	faceplayer
	special BerryJobBoard_Refresh
	msgbox LittlerootRanch_ManagementCenter_Text_BerryGreeting, MSGBOX_DEFAULT

LittlerootRanch_ManagementCenter_EventScript_BerryMenu:
	closemessage
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerrySlot1, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerrySlot2, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerrySlot3, 2
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerrySlot4, 3
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerryBack, 4
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot0
	case 1, LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot1
	case 2, LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot2
	case 3, LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot3
	case 4, LittlerootRanch_ManagementCenter_EventScript_BerryExit
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_BerryExit
	end

@ --- Set slot and jump to shared handler ---
LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot0:
	setvar VAR_0x8004, 0
	setvar VAR_0x8006, 0
	goto LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot
LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot1:
	setvar VAR_0x8004, 1
	setvar VAR_0x8006, 1
	goto LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot
LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot2:
	setvar VAR_0x8004, 2
	setvar VAR_0x8006, 2
	goto LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot
LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot3:
	setvar VAR_0x8004, 3
	setvar VAR_0x8006, 3
	goto LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot

LittlerootRanch_ManagementCenter_EventScript_BerryViewSlot:
	special BerryJobBoard_GetSlotState
	@ State 0 = empty (fulfilled/collected) → wait until tomorrow
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_BerrySlotPending
	special BerryJobBoard_BufferRequestInfo
	@ State 3 = declined → wait until tomorrow
	goto_if_eq VAR_RESULT, 3, LittlerootRanch_ManagementCenter_EventScript_BerrySlotPending
	@ State 2 = complete → auto-collect
	goto_if_eq VAR_RESULT, 2, LittlerootRanch_ManagementCenter_EventScript_BerryComplete
	@ Show request details
	msgbox LittlerootRanch_ManagementCenter_Text_BerryRequestDetail, MSGBOX_DEFAULT
	closemessage
	@ Deliver / Decline / Back
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerryDeliver, 0
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerryDecline, 1
	dynmultipush LittlerootRanch_ManagementCenter_Text_BerryBack, 2
	dynmultistack 0, 0, FALSE, 4, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, LittlerootRanch_ManagementCenter_EventScript_BerryDeliverStart
	case 1, LittlerootRanch_ManagementCenter_EventScript_BerryDeclineConfirm
	case 2, LittlerootRanch_ManagementCenter_EventScript_BerryMenu
	case MULTI_B_PRESSED, LittlerootRanch_ManagementCenter_EventScript_BerryMenu
	end

@ --- Pending slot → wait message ---
LittlerootRanch_ManagementCenter_EventScript_BerrySlotPending:
	msgbox LittlerootRanch_ManagementCenter_Text_BerrySlotWait, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

@ --- Collect reward (request complete) ---
LittlerootRanch_ManagementCenter_EventScript_BerryComplete:
	copyvar VAR_0x8004, VAR_0x8006
	special BerryJobBoard_CollectReward
	buffernumberstring STR_VAR_2, VAR_RESULT
	playse SE_SHOP
	msgbox LittlerootRanch_ManagementCenter_Text_BerryRewardCollected, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

@ --- Deliver berries ---
LittlerootRanch_ManagementCenter_EventScript_BerryDeliverStart:
	copyvar VAR_0x8004, VAR_0x8006
	special BerryJobBoard_CheckBerryInBag
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_BerryNotEnough
	@ Player has enough — deliver them
	special BerryJobBoard_DeliverBerries
	goto_if_eq VAR_RESULT, 1, LittlerootRanch_ManagementCenter_EventScript_BerryDeliverDone
	@ Still in progress (shouldn't happen since we deliver all at once, but just in case)
	msgbox LittlerootRanch_ManagementCenter_Text_BerryDelivered, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

LittlerootRanch_ManagementCenter_EventScript_BerryDeliverDone:
	msgbox LittlerootRanch_ManagementCenter_Text_BerryAllDelivered, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryComplete

LittlerootRanch_ManagementCenter_EventScript_BerryNotEnough:
	msgbox LittlerootRanch_ManagementCenter_Text_BerryNotEnoughBag, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

@ --- Decline ---
LittlerootRanch_ManagementCenter_EventScript_BerryDeclineConfirm:
	msgbox LittlerootRanch_ManagementCenter_Text_BerryDeclineAsk, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LittlerootRanch_ManagementCenter_EventScript_BerryDeclineNo
	copyvar VAR_0x8004, VAR_0x8006
	special BerryJobBoard_DeclineRequest
	goto_if_eq VAR_RESULT, 0, LittlerootRanch_ManagementCenter_EventScript_BerryDeclinedNoPay
	buffernumberstring STR_VAR_1, VAR_RESULT
	playse SE_SHOP
	msgbox LittlerootRanch_ManagementCenter_Text_BerryDeclinedPartial, MSGBOX_DEFAULT
	waitse
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

LittlerootRanch_ManagementCenter_EventScript_BerryDeclinedNoPay:
	msgbox LittlerootRanch_ManagementCenter_Text_BerryDeclinedDone, MSGBOX_DEFAULT
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

LittlerootRanch_ManagementCenter_EventScript_BerryDeclineNo:
	closemessage
	goto LittlerootRanch_ManagementCenter_EventScript_BerryMenu

@ --- Exit ---
LittlerootRanch_ManagementCenter_EventScript_BerryExit:
	msgbox LittlerootRanch_ManagementCenter_Text_BerryBye, MSGBOX_DEFAULT
	release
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

LittlerootRanch_ManagementCenter_Text_MenuAssistant:
	.string "POKéMON Assistant$"

LittlerootRanch_ManagementCenter_Text_MenuDepositAssistant:
	.string "Place Assistant$"

LittlerootRanch_ManagementCenter_Text_MenuWithdrawAssistant:
	.string "Take Back$"

LittlerootRanch_ManagementCenter_Text_MenuSwapAssistant:
	.string "Swap Assistant$"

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
@ Strings - Assistant
@ ==============================================
LittlerootRanch_ManagementCenter_Text_AssistantSlotEmpty:
	.string "This pen's POKéMON ASSISTANT\n"
	.string "slot is empty.\p"
	.string "An assistant helps genderless\n"
	.string "POKéMON produce mutations.$"

LittlerootRanch_ManagementCenter_Text_AssistantIs:
	.string "This pen's assistant is\n"
	.string "{STR_VAR_1}.$"

LittlerootRanch_ManagementCenter_Text_WhichMonAssistant:
	.string "Which POKéMON should be the\n"
	.string "assistant?$"

LittlerootRanch_ManagementCenter_Text_AssistantDeposited:
	.string "{STR_VAR_1} was placed as the\n"
	.string "pen's assistant.$"

LittlerootRanch_ManagementCenter_Text_AssistantWithdrawn:
	.string "Took back {STR_VAR_1} from\n"
	.string "the assistant slot.$"

LittlerootRanch_ManagementCenter_Text_AssistantReturned:
	.string "{STR_VAR_1} was returned\n"
	.string "to you.$"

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

@ ==============================================
@ Strings - Upgrade NPC
@ ==============================================
LittlerootRanch_ManagementCenter_Text_UpgradeGreeting:
	.string "Howdy! Want to expand your\n"
	.string "ranch? I've got what you need.$"

LittlerootRanch_ManagementCenter_Text_UpgradeAddPen:
	.string "Add a Pen$"

LittlerootRanch_ManagementCenter_Text_UpgradeHireTrainer:
	.string "Hire a Trainer$"

LittlerootRanch_ManagementCenter_Text_UpgradeAddAssistant:
	.string "Add POKéMON Assistant$"

LittlerootRanch_ManagementCenter_Text_UpgradeNevermind:
	.string "Never mind$"

LittlerootRanch_ManagementCenter_Text_UpgradePenCost:
	.string "A new pen will cost you\n"
	.string "¥{STR_VAR_1}. Sound good?$"

LittlerootRanch_ManagementCenter_Text_UpgradeTrainerCost:
	.string "A trainer for the next pen\n"
	.string "costs ¥1,500. Interested?$"

LittlerootRanch_ManagementCenter_Text_UpgradeAssistantCost:
	.string "A POKéMON assistant costs\n"
	.string "¥5,000. Want one?$"

LittlerootRanch_ManagementCenter_Text_UpgradePenDone:
	.string "A new pen has been added!\n"
	.string "Check it out at the board.$"

LittlerootRanch_ManagementCenter_Text_UpgradeTrainerDone:
	.string "A trainer has been hired!\n"
	.string "Training is now available.$"

LittlerootRanch_ManagementCenter_Text_UpgradeAssistantDone:
	.string "A POKéMON assistant has\n"
	.string "been assigned! It can help\l"
	.string "influence breeding results.$"

LittlerootRanch_ManagementCenter_Text_UpgradeNotEnough:
	.string "You don't have enough money\n"
	.string "for that...$"

LittlerootRanch_ManagementCenter_Text_UpgradeBye:
	.string "Come back if you need\n"
	.string "anything else!$"

LittlerootRanch_ManagementCenter_Text_UpgradeBerryFields:
	.string "Berry Fields$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenter:
	.string "Ranch Center$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchEast:
	.string "Ranch East$"

LittlerootRanch_ManagementCenter_Text_UpgradeBerryFieldsCost:
	.string "The Berry Fields expansion\n"
	.string "costs ¥5,000. Interested?$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenterCost:
	.string "Expanding to the Ranch Center\n"
	.string "costs ¥5,000. Interested?$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchEastCost:
	.string "The Ranch East expansion\n"
	.string "costs ¥5,000. Interested?$"

LittlerootRanch_ManagementCenter_Text_UpgradeBerryFieldsDone:
	.string "The Berry Fields are now\n"
	.string "open! Head on over!$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchCenterDone:
	.string "The Ranch Center path is\n"
	.string "now clear! Go check it out!$"

LittlerootRanch_ManagementCenter_Text_UpgradeRanchEastDone:
	.string "The Ranch East area is now\n"
	.string "accessible! Enjoy!$"

@ ==============================================
@ Strings - Job Board
@ ==============================================
LittlerootRanch_ManagementCenter_Text_JobGreeting:
	.string "Welcome to the JOB BOARD!\p"
	.string "Trainers are looking for\n"
	.string "certain POKéMON.\p"
	.string "Which request interests you?$"

LittlerootRanch_ManagementCenter_Text_JobSlot1:
	.string "Request 1$"

LittlerootRanch_ManagementCenter_Text_JobSlot2:
	.string "Request 2$"

LittlerootRanch_ManagementCenter_Text_JobSlot3:
	.string "Request 3$"

LittlerootRanch_ManagementCenter_Text_JobSlot4:
	.string "Request 4$"

LittlerootRanch_ManagementCenter_Text_JobBack:
	.string "Back$"

LittlerootRanch_ManagementCenter_Text_JobRequestDetail:
	.string "Wanted: {STR_VAR_1}\n"
	.string "Progress: {STR_VAR_2}\l"
	.string "{STR_VAR_3}$"

LittlerootRanch_ManagementCenter_Text_JobDeliver:
	.string "Deliver$"

LittlerootRanch_ManagementCenter_Text_JobDecline:
	.string "Decline$"

LittlerootRanch_ManagementCenter_Text_JobWhichMon:
	.string "Which POKéMON will you\n"
	.string "hand over?$"

LittlerootRanch_ManagementCenter_Text_JobDelivered:
	.string "Great, thank you!\n"
	.string "We still need more.$"

LittlerootRanch_ManagementCenter_Text_JobAllDelivered:
	.string "That's the last one!\n"
	.string "The order is complete!$"

LittlerootRanch_ManagementCenter_Text_JobRewardCollected:
	.string "Here's your reward:\n"
	.string "¥{STR_VAR_2}! Thank you!$"

LittlerootRanch_ManagementCenter_Text_JobWrongMon:
	.string "That POKéMON doesn't\n"
	.string "match the request.$"

LittlerootRanch_ManagementCenter_Text_JobOnlyOneMon:
	.string "You only have one POKéMON!\n"
	.string "You can't hand it over.$"

LittlerootRanch_ManagementCenter_Text_JobDeclineAsk:
	.string "Are you sure you want to\n"
	.string "decline this request?$"

LittlerootRanch_ManagementCenter_Text_JobDeclinedPartial:
	.string "Request declined.\p"
	.string "Since you delivered some,\n"
	.string "here's ¥{STR_VAR_1}.$"

LittlerootRanch_ManagementCenter_Text_JobDeclinedDone:
	.string "Request declined.\n"
	.string "Check back tomorrow.$"

LittlerootRanch_ManagementCenter_Text_JobSlotPending:
	.string "No request here right now.\n"
	.string "Check back tomorrow.$"

LittlerootRanch_ManagementCenter_Text_JobBye:
	.string "Check back tomorrow for\n"
	.string "new requests!$"

@ ==============================================
@ Strings - Berry Board
@ ==============================================
LittlerootRanch_ManagementCenter_Text_BerryGreeting:
	.string "Welcome to the BERRY BOARD!\p"
	.string "Folks around here are looking\n"
	.string "for specific BERRIES.\p"
	.string "Which request interests you?$"

LittlerootRanch_ManagementCenter_Text_BerrySlot1:
	.string "Request 1$"

LittlerootRanch_ManagementCenter_Text_BerrySlot2:
	.string "Request 2$"

LittlerootRanch_ManagementCenter_Text_BerrySlot3:
	.string "Request 3$"

LittlerootRanch_ManagementCenter_Text_BerrySlot4:
	.string "Request 4$"

LittlerootRanch_ManagementCenter_Text_BerryBack:
	.string "Back$"

LittlerootRanch_ManagementCenter_Text_BerryRequestDetail:
	.string "Wanted: {STR_VAR_1}\n"
	.string "Qty: {STR_VAR_2}   {STR_VAR_3}$"

LittlerootRanch_ManagementCenter_Text_BerryDeliver:
	.string "Deliver$"

LittlerootRanch_ManagementCenter_Text_BerryDecline:
	.string "Decline$"

LittlerootRanch_ManagementCenter_Text_BerryDelivered:
	.string "Thank you! We still need\n"
	.string "a few more.$"

LittlerootRanch_ManagementCenter_Text_BerryAllDelivered:
	.string "That's everything!\n"
	.string "The order is complete!$"

LittlerootRanch_ManagementCenter_Text_BerryRewardCollected:
	.string "Here's your reward:\n"
	.string "¥{STR_VAR_2}! Thank you!$"

LittlerootRanch_ManagementCenter_Text_BerryNotEnoughBag:
	.string "You don't have enough of\n"
	.string "that BERRY in your BAG.$"

LittlerootRanch_ManagementCenter_Text_BerryDeclineAsk:
	.string "Are you sure you want to\n"
	.string "decline this request?$"

LittlerootRanch_ManagementCenter_Text_BerryDeclinedPartial:
	.string "Request declined.\p"
	.string "Since you delivered some,\n"
	.string "here's ¥{STR_VAR_1}.$"

LittlerootRanch_ManagementCenter_Text_BerryDeclinedDone:
	.string "Request declined.\n"
	.string "Check back tomorrow.$"

LittlerootRanch_ManagementCenter_Text_BerrySlotWait:
	.string "No request here right now.\n"
	.string "Check back tomorrow.$"

LittlerootRanch_ManagementCenter_Text_BerryBye:
	.string "Check back tomorrow for\n"
	.string "new berry requests!$"

@ ==============================================
@ Strings - Incense Diffuser
@ ==============================================

@ Upgrade NPC
LittlerootRanch_ManagementCenter_Text_UpgradeAddDiffuser:
	.string "Incense Diffuser$"

LittlerootRanch_ManagementCenter_Text_UpgradeDiffuserCost:
	.string "An Incense Diffuser for one\n"
	.string "pen costs ¥3,000. Interested?$"

LittlerootRanch_ManagementCenter_Text_UpgradeDiffuserDone:
	.string "A new Incense Diffuser has\n"
	.string "been installed!$"

@ Pen sub-menu option
LittlerootRanch_ManagementCenter_Text_MenuIncense:
	.string "Incense$"

@ Incense management
LittlerootRanch_ManagementCenter_Text_IncenseEmpty:
	.string "The diffuser in this pen is\n"
	.string "empty. Install an incense?$"

LittlerootRanch_ManagementCenter_Text_IncenseCurrently:
	.string "This pen's diffuser has\n"
	.string "{STR_VAR_1} installed.$"

LittlerootRanch_ManagementCenter_Text_IncenseReplace:
	.string "Replace$"

LittlerootRanch_ManagementCenter_Text_IncenseRemove:
	.string "Remove$"

LittlerootRanch_ManagementCenter_Text_IncenseInstallDone:
	.string "{STR_VAR_1} has been installed\n"
	.string "in the diffuser!$"

LittlerootRanch_ManagementCenter_Text_IncenseFailed:
	.string "You don't have that incense\n"
	.string "in your BAG.$"

LittlerootRanch_ManagementCenter_Text_IncenseRemoved:
	.string "{STR_VAR_1} was removed and\n"
	.string "returned to your BAG.$"

@ Incense type names for selection menu
LittlerootRanch_ManagementCenter_Text_IncLax:
	.string "Lax Incense$"
LittlerootRanch_ManagementCenter_Text_IncSea:
	.string "Sea Incense$"
LittlerootRanch_ManagementCenter_Text_IncFull:
	.string "Full Incense$"
LittlerootRanch_ManagementCenter_Text_IncLuck:
	.string "Luck Incense$"
LittlerootRanch_ManagementCenter_Text_IncOdd:
	.string "Odd Incense$"
LittlerootRanch_ManagementCenter_Text_IncPure:
	.string "Pure Incense$"
LittlerootRanch_ManagementCenter_Text_IncRock:
	.string "Rock Incense$"
LittlerootRanch_ManagementCenter_Text_IncRose:
	.string "Rose Incense$"
LittlerootRanch_ManagementCenter_Text_IncWave:
	.string "Wave Incense$"
LittlerootRanch_ManagementCenter_Text_IncMutative:
	.string "Mutative Incense$"
