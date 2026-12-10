SlateportCity_Mart_MapScripts::
	.byte 0

SlateportCity_Mart_EventScript_Clerk::
	lock
	faceplayer
	message gText_HowMayIServeYou
	waitmessage
	pokemart SlateportCity_Mart_Pokemart
	checkitem ITEM_HARBOR_MAIL
	goto_if_eq VAR_RESULT, FALSE, SlateportCity_Mart_EventScript_ClerkDone
	setvar VAR_0x8004, 0
	setvar VAR_0x8005, 1
	special SetCurrentChapterStage
SlateportCity_Mart_EventScript_ClerkDone::
	msgbox gText_PleaseComeAgain, MSGBOX_DEFAULT
	release
	end

	.align 2
SlateportCity_Mart_Pokemart:
	.2byte ITEM_POKE_BALL
	.2byte ITEM_GREAT_BALL
	.2byte ITEM_POTION
	.2byte ITEM_SUPER_POTION
	.2byte ITEM_ANTIDOTE
	.2byte ITEM_PARALYZE_HEAL
	.2byte ITEM_ESCAPE_ROPE
	.2byte ITEM_REPEL
	.2byte ITEM_HARBOR_MAIL
	pokemartlistend

SlateportCity_Mart_EventScript_BlackBelt::
	generic_npc_talk 2 @ mart

SlateportCity_Mart_EventScript_Man::
	generic_npc_talk 2 @ mart

