@ Chapter hinter NPCs (design_city_npcs.md, "City planning", step 6). The NPC's own script does
@     chapter_hinter slot, beat, selector  (macro in asm/macros/event.inc)
@ using the values of its HinterPlacement record (city_hinters.h), then falls back to its generic text when
@ VAR_RESULT is FALSE (no text for the current state). On TRUE the hint has been shown and closed.

Common_EventScript_TryChapterHint::
	special ShowCurrentChapterHint
	goto_if_eq VAR_RESULT, FALSE, Common_EventScript_NopReturn
	lock
	faceplayer
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	closemessage
	release
	return

@ Generic NPC talk (design_city_npcs.md, "NPC dialogue"): the NPC's own script, or the fallback of a hinter, is
@     generic_npc_talk role
@ and always has a text from the pools.
Common_EventScript_GenericNpcTalk::
	lock
	faceplayer
	special ShowGenericNpcTalk
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	closemessage
	release
	end

@ Route NPC talk (design_city_npcs.md, "Suburban routes"): the NPC's own script is
@     generic_route_npc_talk
@ on a map named by an outside-city special location (ShowRouteNpcTalk finds its region tile by the MAPSEC).
Common_EventScript_GenericRouteNpcTalk::
	lock
	faceplayer
	special ShowRouteNpcTalk
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	closemessage
	release
	end

@ Pokémon Center news NPC (design_city_npcs.md, "City planning"): the NPC's own script is
@     goto Common_EventScript_PokemonCenterNews
@ ShowPokemonCenterNews always has a text (generic lines are its fallback), so the NPC needs no text of its own.
@ The reader hides behind a newspaper (an overlay object on its tile), so it turns toward the player only from the
@ sides, and turns back afterwards.
Common_EventScript_PokemonCenterNews::
	lock
	switch VAR_FACING
	case DIR_EAST, Common_EventScript_PokemonCenterNews_FacePlayer
	case DIR_WEST, Common_EventScript_PokemonCenterNews_FacePlayer
	goto Common_EventScript_PokemonCenterNews_Read
	end

Common_EventScript_PokemonCenterNews_FacePlayer::
	faceplayer
	goto Common_EventScript_PokemonCenterNews_Read
	end

Common_EventScript_PokemonCenterNews_Read::
	special ShowPokemonCenterNews
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	closemessage
	applymovement VAR_LAST_TALKED, Common_Movement_FaceOriginalDirection
	waitmovement 0
	release
	end
