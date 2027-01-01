/* P_inter.c */


#include "doomdef.h"
#include "p_local.h"
#include "st_main.h"
#include "st_inter.h"

/*
===============================================================================

							GET STUFF

===============================================================================
*/

void P_SetStarPosts(uint8_t starpostnum)
{
	for (mobj_t *node = mobjhead.next; node != (void*)&mobjhead; node = node->next)
    {
		if (node->type != MT_STARPOST)
			continue;

		if (node->health > starpostnum)
			continue;

		P_SetMobjState(node, mobjinfo[MT_STARPOST].seestate);
    }
}

void P_TouchStarPost(mobj_t *starpost, player_t *player)
{
	if (player->starpostnum >= starpost->health)
		return; // Already hit

	player->starpostnum = starpost->health;
	player->starpostx = player->mo->x >> FRACBITS;
	player->starposty = player->mo->y >> FRACBITS;
	player->starpostz = starpost->z;
	player->starpostangle = starpost->angle >> ANGLETOFINESHIFT;
	player->starposttime = leveltime;

	P_SetStarPosts(starpost->health);

	P_SetMobjState(starpost, mobjinfo[starpost->type].painstate);
	S_StartSound(starpost, mobjinfo[starpost->type].painsound);
}

/*
==================
=
= P_TouchSpecialThing
=
==================
*/

boolean P_CanPickupItem(player_t *player)
{
	if (player->powers[pw_flashing] > (FLASHINGTICS>>3)*7 && player->powers[pw_flashing] <= FLASHINGTICS)
		return false;

	return true;
}

static boolean P_DoSpring(mobj_t *spring, player_t *player)
{
	const mobjinfo_t *playerinfo = &mobjinfo[player->mo->type];
	const mobjinfo_t *springinfo = &mobjinfo[spring->type];
	fixed_t vertispeed = springinfo->mass << FRACBITS;
	fixed_t horizspeed = springinfo->damage << FRACBITS;

	if (gamemapinfo.mapNumber == 12)
		vertispeed = 26 << FRACBITS;

	if (player->pflags & PF_VERTICALFLIP)
		vertispeed *= -1;

	if ((horizspeed && vertispeed) || (player && player->homingTimer > 0)) // Mimic SA
	{
		player->mo->momx = player->mo->momy = player->mo->momz = 0;
		P_UnsetThingPosition(player->mo);
		player->mo->x = spring->x;
		player->mo->y = spring->y;
		P_SetThingPosition(player->mo);
		player->forwardmove = player->sidemove = 0;

		if (player->homingTimer > 0 && spring->type == MT_SPRINGSHELL)
			player->justSprung = TICRATE / 4;
		else if (spring->type == MT_YELLOWSPRING)
			player->justSprung = TICRATE / 2;
		else
			player->justSprung = TICRATE;
	}

	boolean totallySideways = false;
	if (vertispeed > 0)
		player->mo->z = spring->z + (spring->theight << FRACBITS) + 1;
	else if (vertispeed < 0)
		player->mo->z = spring->z - (player->mo->theight << FRACBITS) - 1;
	else
	{
		fixed_t offx = 0;
		fixed_t offy = 0;
		// Horizontal springs teleport you in FRONT of them.
		player->mo->momx = player->mo->momy = 0;
		totallySideways = true;

		// Overestimate the distance to position you at
		P_ThrustValues(spring->angle, (springinfo->radius + playerinfo->radius + 1) * 2, &offx, &offy);

		// Make it square by clipping
		if (offx > (springinfo->radius + playerinfo->radius + 1))
			offx = springinfo->radius + playerinfo->radius + 1;
		else if (offx < -(springinfo->radius + playerinfo->radius + 1))
			offx = -(springinfo->radius + playerinfo->radius + 1);

		if (offy > (springinfo->radius + playerinfo->radius + 1))
			offy = springinfo->radius + playerinfo->radius + 1;
		else if (offy < -(springinfo->radius + playerinfo->radius + 1))
			offy = -(springinfo->radius + playerinfo->radius + 1);

		// Set position!
		P_UnsetThingPosition(player->mo);
		player->mo->x = spring->x + offx;
		player->mo->y = spring->y + offy;
		P_SetThingPosition(player->mo);

		// Go into a spin
		P_ResetScore(player);
		player->pflags |= PF_SPINNING;
		P_SetMobjState(player->mo, S_PLAY_ATK1);
		player->pflags |= PF_USEDOWN;
		player->mo->momz = 0;
		if (player->pflags & PF_VERTICALFLIP)
			player->mo->z = spring->z + (spring->theight << FRACBITS) - P_GetPlayerSpinHeight();
		else
			player->mo->z = spring->z;
	}

	if (vertispeed)
		player->mo->momz = vertispeed;

	if (horizspeed)
		P_InstaThrust(player->mo, spring->angle, horizspeed);

	if (player)
	{
		int pflags;

		if (horizspeed)
		{
			player->justSprung = totallySideways ? TICRATE >> 2 : TICRATE;
			player->mo->angle = spring->angle;
		}

		{
			boolean wasSpindashing = false;//player->dashspeed > 0;

			pflags = player->pflags & (PF_STARTJUMP | PF_JUMPED | PF_SPINNING | PF_THOKKED); // Save these to restore later.

			if (wasSpindashing) // Ensure we're in the rolling state, and not spindash.
				P_SetMobjState(player->mo, S_PLAY_ATK1);
		}

		P_ResetPlayer(player);

		if (!vertispeed)
		{
			if (pflags & (PF_JUMPED|PF_SPINNING))
			{
				player->pflags |= pflags;
//				player->secondjump = secondjump;
			}
			else if (P_IsObjectOnGround(player->mo))
				P_SetMobjState(player->mo, S_PLAY_RUN1); // We'll break into a run on the next tic
			else
				P_SetMobjState(player->mo, (player->mo->momz > 0) ? S_PLAY_SPRING : S_PLAY_FALL1);
		}
		else if (P_MobjFlip(player->mo)*vertispeed > 0)
			P_SetMobjState(player->mo, S_PLAY_SPRING);
		else
			P_SetMobjState(player->mo, S_PLAY_FALL1);

		player->pflags &= ~PF_JUMPED;

		// Egg Colosseum
		if (gamemapinfo.mapNumber == 12)
			player->pflags |= PF_SPRINGSHELL;
	}

	S_StartSound(player->mo, springinfo->painsound);
	return true;
}

void A_EggShieldBroken(mobj_t *actor);

void P_TouchSpecialThing (mobj_t *special, mobj_t *toucher)
{
	player_t	*player;
	int			sound;

	if (!toucher->player)
		return;

	sound = sfx_None;	
	player = &players[toucher->player - 1];
	if (toucher->health <= 0)
		return;						/* can happen with a sliding player corpse */

	if ((special->flags & MF_RINGMOBJ) && (special->flags & MF_SPECIAL))
	{
		if (special->type == MT_YELLOWSPRING || special->type == MT_YELLOWDIAG || special->type == MT_YELLOWHORIZ
			|| special->type == MT_REDSPRING || special->type == MT_REDDIAG || special->type == MT_REDHORIZ)
		{
			ringmobj_t *spring = (ringmobj_t*)special;
			mobj_t temp;
			temp.type = special->type;
			temp.x = spring->x << FRACBITS;
			temp.y = spring->y << FRACBITS;
			temp.z = spring->z << FRACBITS;
			temp.theight = mobjinfo[spring->type].height >> FRACBITS;
			temp.angle = spring->pad << ANGLETOFINESHIFT;
			P_DoSpring(&temp, player);
			return;
		}
		else if (special->type >= MT_RING_BOX
		 && special->type <= MT_1UP_BOX)
		{
			if ((player->pflags & PF_JUMPED) || (player->pflags & PF_SPINNING))
			{
				if (((player->pflags & PF_VERTICALFLIP) && toucher->momz > 0)
					|| (!(player->pflags & PF_VERTICALFLIP) && toucher->momz < 0))
				{
					toucher->momz = -toucher->momz;
				}

				P_DamageMobj(special, toucher, toucher, 1);

				// For some reason this has to be duplicated here. Annoying.
				if (player && (player->pflags & PF_THOKKED) && player->homingTimer > 0)
				{
					player->mo->target = NULL;
					player->mo->momx >>= 1;
					player->mo->momy >>= 1;
					player->mo->momz >>= 1;
					player->homingTimer = 0;
					player->pflags &= ~PF_THOKKED;
					player->pflags &= ~PF_ELEMENTALBOUNCE;

					if (player->mo->momz < 8*FRACUNIT)
						player->mo->momz = 8*FRACUNIT;
				}
			}

			return;
		}
		else if (special->type == MT_EGGSHIELD)
		{
			ringmobj_t *shield = (ringmobj_t*)special;
			const mobjinfo_t *sInfo = &mobjinfo[shield->type];
			const angle_t specialAngle = shield->pad << ANGLETOFINESHIFT;
			angle_t angle = R_PointToAngle2(shield->x << FRACBITS, shield->y << FRACBITS, toucher->x, toucher->y) - specialAngle;
			fixed_t touchspeed = P_AproxDistance(toucher->momx, toucher->momy);
			if (touchspeed < FRACUNIT)
				touchspeed = FRACUNIT;

			// Blocked by the shield?
			if (!(angle > ANG90 && angle < ANG270) && !player->powers[pw_flashing])
			{
				toucher->momx = P_ReturnThrustX(specialAngle, touchspeed);
				toucher->momy = P_ReturnThrustY(specialAngle, touchspeed);
				toucher->momz = -toucher->momz >> 1;
				player->homingTimer = 0;

				// Play a bounce sound?
				S_StartSound(toucher, sInfo->painsound);
			}
			else if (player->pflags & (PF_SPINNING|PF_JUMPED))
			{
				// Shatter the shield!
				toucher->momx = -toucher->momx >> 1;
				toucher->momy = -toucher->momy >> 1;
				toucher->momz = -toucher->momz >> 1;
				player->homingTimer = 0;

				// Swap out the shield with a full mobj for animating it
				mobj_t *busted = P_SpawnMobj(shield->x << FRACBITS, shield->y << FRACBITS, shield->z << FRACBITS, MT_EGGSHIELDSHATTER);
				busted->angle = specialAngle;

				P_InstaThrust(busted, busted->angle, 3*FRACUNIT);
				busted->momz = 4*FRACUNIT;

//				S_StartSound(toucher, sInfo->deathsound);
				S_StartSound(toucher, sfx_wbreak);

				for (mobj_t *guard = mobjhead.next; guard != (void*)&mobjhead; guard = guard->next)
				{
					ringmobj_t *shieldPtr = (ringmobj_t*)guard->momz;

					if (shieldPtr == shield)
					{
						A_EggShieldBroken(guard);
						break;
					}
				}

				P_RemoveMobj((mobj_t*)shield);
			}
			return;
		}

		if (!P_CanPickupItem(player))
			return;

		if (special->type == MT_RING)
		{
			ringmobj_t *ring = (ringmobj_t*)special;
			player->lossCount = 0;
			P_SpawnMobj(ring->x << FRACBITS, ring->y << FRACBITS, ring->z << FRACBITS, MT_SPARK);
			P_GivePlayerRings(player, 1);
			sound = mobjinfo[special->type].deathsound;
			player->itemcount++;
		}
		else if (special->type == MT_TOKEN)
		{
			ringmobj_t *ring = (ringmobj_t*)special;
			tokens++;
			tokenbits |= ring->pad;
			P_SpawnMobj(ring->x << FRACBITS, ring->y << FRACBITS, ring->z << FRACBITS, MT_SPARK);
			sound = mobjinfo[special->type].deathsound;
		}
		else if (special->type == MT_BLUESPHERE)
		{
			gamemapinfo.spheresNeeded--;
			sound = mobjinfo[special->type].deathsound;

			if (gamemapinfo.spheresNeeded <= 0)
			{
				gamemapinfo.spheresNeeded = 0;
				for (int p = 0; p < MAXPLAYERS; p++)
					players[p].exiting = 1;

				toucher->momx = toucher->momy = toucher->momz = 0;

				stagefailed = false;
				emeralds |= (1 << (gamemapinfo.mapNumber - SSTAGE_START));

				// Change music to chaos emerald get
				S_StartSong(gameinfo.emeraldMus, 0, cdtrack_emerald);
			}
		}
		else if (special->type == MT_TORCH)
		{
			if (player->shield != SH_ELEMENTAL)
				P_DamageMobj(toucher, special, special, 1);
			return;
		}
		else if (special->type == MT_SMALLMACE || special->type == MT_BIGMACE)
		{
			P_DamageMobj(toucher, special, special, 1);
			return;
		}
		else if (special->type == MT_SMALLGRABCHAIN
			|| special->type == MT_BIGGRABCHAIN)
		{
			if (!(player->pflags & PF_MACESPIN))
			{
				if (P_MobjFlip(toucher) * toucher->momz > 0) // Only activates when falling downward or on a surface
					return;

				if (player->powers[pw_flashing])
					return;

				P_ResetPlayer(player);

				// disable controls shortly
				player->justSprung = TICRATE >> 2;
				player->pflags |= PF_MACESPIN;

				if (special->type == MT_HOOK)
				{
					player->pflags |= PF_MACEHANG;
					S_StartSound(toucher, sfx_s3k_4a);
					P_SetMobjState(toucher, S_PLAY_HANG);
				}
				else
				{
					S_StartSound(toucher, sfx_s3k_3c);
					P_SetMobjState(toucher, S_PLAY_ATK1);
				}

				toucher->target = special;
			}

			return;
		}
		
		P_RemoveMobj (special);

		if (sound <= sfx_None)
			return;

		if (player == &players[consoleplayer] || (splitscreen && player == &players[consoleplayer^1]))
			toucher = NULL;
		S_StartSound (toucher, sound);
		return;
	}
	else if (special->type == MT_HOOK)
	{
		if (!(player->pflags & PF_MACESPIN))
		{
			if (P_MobjFlip(toucher) * toucher->momz > 0) // Only activates when falling downward or on a surface
				return;

			if (player->powers[pw_flashing])
				return;

			P_ResetPlayer(player);

			// disable controls shortly
			player->justSprung = TICRATE >> 2;
			player->pflags |= PF_MACESPIN;

			player->pflags |= PF_MACEHANG;
			S_StartSound(toucher, sfx_s3k_4a);
			P_SetMobjState(toucher, S_PLAY_HANG);

			toucher->target = special;
		}
		
		return;
	}

	// Ignore eggman in "ouchie" mode
	if ((mobjinfo[special->type].spawnhealth > 1) && (special->flags2 & MF2_FRET))
		return;

	if (special->type == MT_EGGGUARD && special->momz)
	{
		if ((player->pflags & PF_JUMPED) || (player->pflags & PF_SPINNING) || player->powers[pw_invulnerability])
		{
			// Nothin'
		}
		else
			P_DamageMobj(toucher, special, special, 1);
		return;
	}

	if ((special->flags2 & MF2_SHOOTABLE) && !(special->flags2 & MF2_MISSILE))
	{
		if (special->flags2 & MF2_ENEMY) // enemy rules
		{
			if (special->health > 0)
			{
				if (special->type == MT_SPRINGSHELL)
				{
					fixed_t tmz = toucher->z - toucher->momz;
					fixed_t tmznext = toucher->z;
					fixed_t shelltop = special->z + (special->theight << FRACBITS);
					fixed_t sprarea = 16*FRACUNIT;

					if ((tmznext <= shelltop && tmz > shelltop) || (tmznext > shelltop - sprarea && tmznext < shelltop))
					{
						P_DoSpring(special, player);
						player->pflags |= PF_SPRINGSHELL;
						return;
					}
					else if (tmz > shelltop - sprarea && tmz < shelltop) // Don't damage people springing up / down
						return;
				}
				else if (special->type == MT_FACESTABBER)
				{
					if (special->state == S_FACESTABBER_CHARGE3)
					{
						// If you hit him head on, you get hurt instead.
						angle_t botToPlayer = R_PointToAngle2(special->x, special->y, toucher->x - toucher->momx, toucher->y - toucher->momy);
						if (botToPlayer < special->angle + ANG90
							&& botToPlayer > special->angle - ANG90)
						{
							P_DamageMobj(toucher, special, special, 1);
							return;
						}
					}
				}
			}

			if ((player->pflags & PF_JUMPED) || (player->pflags & PF_SPINNING) || player->powers[pw_invulnerability])
			{
				if (((player->pflags & PF_VERTICALFLIP) && toucher->momz > 0)
					|| (!(player->pflags & PF_VERTICALFLIP) && toucher->momz < 0))
					toucher->momz = -toucher->momz;

				P_DamageMobj(special, toucher, toucher, 1);
			}
			else
				P_DamageMobj(toucher, special, special, 1);

			if (mobjinfo[special->type].spawnhealth > 1) // Multi-hit? Bounce back!
			{
				toucher->momx = -toucher->momx;
				toucher->momy = -toucher->momy;
			}
		}
		else // A monitor or something else we can pop
		{
			if ((player->pflags & PF_JUMPED) || (player->pflags & PF_SPINNING))
			{
				if (((player->pflags & PF_VERTICALFLIP) && toucher->momz > 0)
					|| (!(player->pflags & PF_VERTICALFLIP) && toucher->momz < 0))
					toucher->momz = -toucher->momz;

				P_DamageMobj(special, toucher, toucher, 1);
			}
		}
		
		return;
	}

	if (special->type == MT_STARPOST)
	{
		P_TouchStarPost(special, player);
		return;
	}

	if (!P_CanPickupItem(player))
		return;

	switch(special->type)
	{
		case MT_GOOP:
			P_DamageMobj(toucher, special, special, 1);
			special->latecall = LC_REMOVE_MOBJ;
			return;
		case MT_ATTRACTRING:
		case MT_FLINGRING:
			P_SpawnMobj(special->x, special->y, special->z, MT_SPARK);
			P_GivePlayerRings(player, 1);
			sound = mobjinfo[special->type].deathsound;
		break;
		case MT_EXTRALARGEBUBBLE:
			if (player->shield == SH_ELEMENTAL)
				return;
			
			if (special->state != S_EXTRALARGEBUBBLE)
				return;

			if (special->z < toucher->z
				|| special->z > toucher->z + ((toucher->theight << FRACBITS)*2/3))
				return; // Only go in the mouth

			if (player->powers[pw_underwater] <= 12*TICRATE + 1)
				P_RestoreMusic(player);

			if (player->powers[pw_underwater] < UNDERWATERTICS + 1)
				player->powers[pw_underwater] = UNDERWATERTICS + 1;

			P_SetMobjState(special, S_POP1);
			P_SetMobjState(toucher, S_PLAY_GASP);
			S_StartSound(toucher, sfx_s3k_38);
			P_ResetPlayer(player);
			toucher->momx = toucher->momy = toucher->momz = 0;
			return;

		default:
			break;
	}

	P_RemoveMobj (special);

	if (sound <= sfx_None)
		return;

	if (player == &players[consoleplayer] || (splitscreen && player == &players[consoleplayer^1]))
		toucher = NULL;
	S_StartSound (toucher, sound);
}

/*
==============
=
= KillMobj
=
==============
*/

void P_KillMobj (mobj_t *source, mobj_t *target)
{
	const mobjinfo_t* targinfo = &mobjinfo[target->type];

	target->flags2 &= ~(MF2_SHOOTABLE|MF2_FLOAT);
	
	if (target->player)
	{
		player_t* player = &players[target->player - 1];
		target->flags &= ~MF_SOLID;
		player->playerstate = PST_DEAD;
		player->deadTimer = 1;

		if (netgame == gt_coop)
			R_ResetResp(player);

		target->momx = target->momy = 0;

		if (!(player->pflags & PF_DROWNED))
			P_SetObjectMomZ(target, 14*FRACUNIT, false);
		else
			P_SetObjectMomZ(target, FRACUNIT/8, false);
	}

	if (target->player && (players[target->player-1].pflags & PF_DROWNED))
	{
		P_SetMobjState(target, targinfo->xdeathstate);
		S_StartSound(target, targinfo->attacksound);
	}
	else
	{
		P_SetMobjState (target, targinfo->deathstate);
		S_StartSound(target, targinfo->deathsound);
	}

	if (source && source->player && (target->flags2 & MF2_ENEMY))
	{
		VINT score = 100;
		mobj_t *scoremobj = P_SpawnMobj(target->x, target->y, target->z + (target->theight << FRACBITS >> 1), MT_SCORE);
		statenum_t scoreState = mobjinfo[MT_SCORE].spawnstate;
		player_t* player = &players[source->player - 1];

		player->scoreAdd++;
		if (player->scoreAdd == 1)
		{
			score = 100; // Score! Tails 03-01-2000
		}
		else if (player->scoreAdd == 2)
		{
			score = 200; // Score! Tails 03-01-2000
			scoreState += 1;
		}
		else if (player->scoreAdd == 3)
		{
			score = 500; // Score! Tails 03-01-2000
			scoreState += 2;
		}
		else// if (player->scoreAdd >= 4)
		{
			score = 1000; // Score! Tails 03-01-2000
			scoreState += 3;
		}

		if (target->type == MT_EGGMOBILE || target->type == MT_EGGMOBILE2 || target->type == MT_EGGMOBILE4)
		{
			score = 1000;
			scoreState = mobjinfo[MT_SCORE].spawnstate + 3;

			if (target->type == MT_EGGMOBILE2)
			{
				for (mobj_t *mo = mobjhead.next ; mo != (void *)&mobjhead; mo = mo->next)
				{					
					if (mo->type == MT_GOOP)
						mo->latecall = LC_REMOVE_MOBJ;
				}
			}
		}

		if (target->type == MT_EGGMOBILE4)
		{
			target->movedir = 0; // Remove the maces
			target->movecount = 0;

			thinker_t *node = thinkercap.next;
			while (node != &thinkercap)
			{
				if (node->function == T_SwingMace)
				{
					swingmace_t *sm = (swingmace_t*)node;
					sm->mspeed = 1;
				}

				node = node->next;
			}

			// Switch any brambles back to grass
			for (int s = 0; s < numsectors; s++)
			{
				sector_t *sec = I_TO_SEC(s);
				if (sec->floorpic == R_FlatNumForName("CEBRAMBL")) // Brambles
				{
					sec->special = 0;
					sec->floorpic = R_FlatNumForName("CEZGRS1"); // Grassy dirt
				}
			}
		}

		P_SetMobjState(scoremobj, scoreState);
		P_AddPlayerScore(player, score);

		target->momx = target->momy = target->momz = 0;

		if (!(target->type == MT_EGGMOBILE || target->type == MT_EGGMOBILE2 || target->type == MT_EGGMOBILE4))
		{
			// Spawn a flicky
			const mobjtype_t flickies[4] = { MT_FLICKY_01, MT_FLICKY_02, MT_FLICKY_03, MT_FLICKY_12 };
			mobj_t *flicky = P_SpawnMobj(target->x, target->y, target->z + (target->theight << FRACBITS>> 1), flickies[P_Random() % 4]);
			flicky->momz = 4*FRACUNIT;
			flicky->target = player->mo;
		}

		target->target = NULL;
	}
}



/*
=================
=
= P_DamageMobj
=
= Damages both enemies and players
= inflictor is the thing that caused the damage
= 		creature or missile, can be NULL (slime, etc)
= source is the thing to target after taking damage
=		creature or NULL
= Source and inflictor are the same for melee attacks
= source can be null for barrel explosions and other environmental stuff
==================
*/

static void P_DoPlayerPain(player_t *player, mobj_t *source, mobj_t *inflictor)
{
	angle_t ang;

	player->mo->z++; // Lift off the ground a little

	if (player->pflags & PF_UNDERWATER)
		player->mo->momz = (4 << FRACBITS) * P_MobjFlip(player->mo);
	else
		player->mo->momz = 452198 /*6.9*/ * P_MobjFlip(player->mo);

	ang = ((player->mo->momx || player->mo->momy) ? R_PointToAngle2(0, 0, player->mo->momx, player->mo->momy) : player->mo->angle);

	P_InstaThrust(player->mo, ang, -6*FRACUNIT);

	P_ResetPlayer(player);
	P_SetMobjState(player->mo, mobjinfo[player->mo->type].painstate);
	player->powers[pw_flashing] = FLASHINGTICS;
}

static void P_RingDamage(player_t *player, mobj_t *inflictor, mobj_t *source, int damage)
{
	P_PlayerRingBurst(player, damage);
	P_DoPlayerPain(player, source, inflictor);
	S_StartSound(player->mo, mobjinfo[player->mo->type].painsound);
	player->mo->health = player->health = 1;
}

void P_BlackOw(player_t *player)
{
	S_StartSound(player->mo, sfx_s3k_4e);

	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (playeringame[i] && P_AproxDistance(player->mo->x - players[i].mo->x,
			player->mo->y - players[i].mo->y) < 1536*FRACUNIT)
			players[i].whiteFlash = 4;
	}

	// TODO: Use blockmap!
	for (mobj_t *node = mobjhead.next; node != (void*)&mobjhead; node = node->next)
    {
		if ((node->flags2 & MF2_ENEMY) && P_AproxDistance(node->x - player->mo->x, node->y - player->mo->y) < 1536*FRACUNIT)
			P_DamageMobj(node, player->mo, player->mo, 1);
    }

	player->shield = 0;
}

static void P_ShieldDamage(player_t *player, mobj_t *inflictor, mobj_t *source, int damage)
{
	P_DoPlayerPain(player, source, inflictor);

	if (player->shield == SH_FORCE2)
		player->shield = SH_FORCE1;
	else if (player->shield == SH_ARMAGEDDON)
	{
		P_BlackOw(player);
		player->shield = 0;
		return;
	}
	else
		player->shield = 0;

	S_StartSound(player->mo, mobjinfo[player->mo->type].deathsound);
}

void A_MonitorPop(ringmobj_t *actor, mobjtype_t iconType)
{
	// Spawn the "pop" explosion.
	mobj_t *pop = P_SpawnMobj(actor->x << FRACBITS, actor->y << FRACBITS, (actor->z + (mobjinfo[actor->type].height>>2)) << FRACBITS, MT_EXPLODE);
	if (mobjinfo[actor->type].deathsound)
		S_StartSound(pop, mobjinfo[actor->type].deathsound);

	actor->type = MT_BUSTED_BOX;
	// de-solidify
	actor->flags &= ~MF_SOLID;
	actor->flags &= ~MF_SPECIAL;
	actor->flags |= MF_NOCLIP;

	if (iconType == 0)
	{
//		CONS_Printf("A_MonitorPop(): 'damage' field missing powerup item definition.\n");
		return;
	}

	mobj_t *newmobj = P_SpawnMobj(actor->x << FRACBITS, actor->y << FRACBITS, (actor->z << FRACBITS) + 13*FRACUNIT, iconType);
	newmobj->target = players[0].mo; // TODO: Not multiplayer compatible, but don't care right now
}

void P_DamageMobj(mobj_t *target, mobj_t *inflictor, mobj_t *source, int damage)
{
	player_t	*player;
	const mobjinfo_t* targinfo = &mobjinfo[target->type];

	if (target->flags & MF_RINGMOBJ)
	{
		if (target->type >= MT_RING_BOX
		 	&& target->type <= MT_1UP_BOX)
		{
			mobjtype_t iconType = mobjinfo[target->type].damage;
			A_MonitorPop((ringmobj_t*)target, iconType);
		}
		return;
	}

	if ( !(target->flags2 & MF2_SHOOTABLE) )
		return;						/* shouldn't happen... */

	if (target->health <= 0)
		return;

	if (targinfo->spawnhealth > 1)
	{
		if (target->flags2 & MF2_FRET) // Currently flashing from being hit
			return;

		if (target->health > 1)
			target->flags2 |= MF2_FRET;

		if (inflictor && inflictor->player)
		{
			if (players[inflictor->player - 1].homingTimer)
				players[inflictor->player - 1].homingTimer = 0;
		}
	}
	
	player = target->player ? &players[target->player - 1] : NULL;

/* */
/* player specific */
/* */
	if (player)
	{
		if (player->exiting || leveltime < 3*TICRATE)
			return;

		P_ResetPlayer(player);

		if (damage == 10000) // magic number for instant death
			P_KillMobj(source, target);
		else if ( damage < 10000 )
		{
			if (player->powers[pw_invulnerability] || player->powers[pw_flashing] )
				return;

			if (player->shield)
				P_ShieldDamage(player, inflictor, source, damage);
			else if (player->mo->health > 1) // Rings without shield
				P_RingDamage(player, inflictor, source, damage);
			else
				P_KillMobj(source, player->mo);

			if (damage == 5)
				S_StartSound(player->mo, sfx_s3k_37);
		}
		else
			return;

		if (player->health < 0)
			player->health = 0;

		return;	
	}
	else if (targinfo->painstate)
		P_SetMobjState(target, targinfo->painstate);

/* */
/* do the damage */
/*		 */
	while (damage > 0)
	{
		target->health--;
		damage--;

		if (target->type == MT_EGGMOBILE4)
		{
			thinker_t *node = thinkercap.next;
			while (node != &thinkercap)
			{
				if (node->function == T_SwingMace)
				{
					swingmace_t *sm = (swingmace_t*)node;

					uint8_t oldSpeed = sm->mspeed;

					if (target->health == targinfo->damage)
						sm->mspeed = 16;
					else
						sm->mspeed += 12;

					// Compensate mphase so maces don't teleport
					sm->mphase = ((oldSpeed * (leveltime + sm->mphase) / sm->mspeed) - leveltime) & FINEMASK;
				}

				node = node->next;
			}

			if (target->health >= targinfo->damage)
			{
				uint8_t tag = 99 + (targinfo->spawnhealth - target->health);

				// Collapse a floor
				quake.time = 2*TICRATE;
				quake.intensity = 12;

				for (int s = -1; (s = P_FindSectorWithTag(tag, s)) >= 0;)
				{
					floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
					P_AddThinker (&floor->thinker);
					floor->thinker.function = T_MoveFloor;
					floor->type = boss4DropFloor;
					floor->crush = true;
					floor->direction = -1;
					floor->delayTimer = floor->delay = 2*TICRATE;
					floor->sector = I_TO_SEC(s);
					floor->speed = 8*FRACUNIT;
					floor->texture = R_FlatNumForName("CEBRAMBL");
					floor->floordestheight = (floor->sector->floorheight >> FRACBITS) - 32;
				}
			}

			if (target->health == targinfo->damage)
			{
				ceiling_t *ceiling = Z_Calloc (sizeof(*ceiling), PU_LEVSPEC);
				P_AddThinker (&ceiling->thinker);
				ceiling->thinker.function = T_MoveCeiling;
				ceiling->sector = I_TO_SEC(P_FindSectorWithTag(104, -1));
				ceiling->crush = false;
				ceiling->direction = 1; // Up
				ceiling->type = raiseCeiling;
				ceiling->upspeed = 8*FRACUNIT;
				ceiling->topheight = 3072;
				ceiling->sector->ceilingheight += 8*FRACUNIT;

				if (ceiling->sector->specialdata)
					P_RemoveThinker(SPTR_TO_LPTR_NN(ceiling->sector->specialdata));

				ceiling = Z_Calloc (sizeof(*ceiling), PU_LEVSPEC);
				P_AddThinker (&ceiling->thinker);
				ceiling->thinker.function = T_MoveCeiling;
				ceiling->sector = I_TO_SEC(P_FindSectorWithTag(255, -1));
				ceiling->crush = false;
				ceiling->direction = 1; // Up
				ceiling->type = raiseCeiling;
				ceiling->upspeed = 8*FRACUNIT;
				ceiling->topheight = 3072;
				ceiling->sector->ceilingheight += 8*FRACUNIT;

				ceiling = Z_Calloc (sizeof(*ceiling), PU_LEVSPEC);
				P_AddThinker (&ceiling->thinker);
				ceiling->thinker.function = T_MoveCeiling;
				ceiling->sector = I_TO_SEC(P_FindSectorWithTag(254, -1));
				ceiling->crush = false;
				ceiling->direction = 1; // Up
				ceiling->type = raiseCeiling;
				ceiling->upspeed = 8*FRACUNIT;
				ceiling->topheight = 3072;
				ceiling->sector->ceilingheight += 8*FRACUNIT;

				// Buttons
				sector_t *button = I_TO_SEC(P_FindSectorWithTag(105, -1));
				button->floorheight = 936*FRACUNIT;
				button->special = 0;

				button = I_TO_SEC(P_FindSectorWithTag(106, -1));
				button->floorheight = 936*FRACUNIT;
				button->special = 0;

				button = I_TO_SEC(P_FindSectorWithTag(107, -1));
				button->floorheight = 936*FRACUNIT;
				button->special = 0;

				for (mobj_t *node = mobjhead.next; node != (void*)&mobjhead; node = node->next)
				{
					if (node->type != MT_LOCKONINF)
						continue;

					node->flags2 |= MF2_DONTDRAW;
				}
			}
		}

		if (target->health == 0)
		{
			P_KillMobj (source, target);
			return;
		}
	}

//	S_StartSound(target, targinfo->painsound);
			
	if (source && source != target)
	{	/* if not intent on another player, chase after this one */

		target->target = source;
		if (target->state == targinfo->spawnstate && targinfo->seestate != S_NULL)
			P_SetMobjState(target, targinfo->seestate);
	}
}

