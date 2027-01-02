/* P_user.c */

#include "doomdef.h"
#include "p_local.h"
#include "st_main.h"
#include "p_camera.h"

#define ANG5 (ANG90 / 18)

#define SLOWTURNTICS 10
#define STOPSPEED FRACUNIT / 16
#define FRICTION 0xd240

boolean spindashPlayerOriented = false;

void P_KillMobj(mobj_t *source, mobj_t *target);

/*
==================
=
= P_Thrust
=
= moves the given origin along a given angle
=
==================
*/

void P_ThrustValues(angle_t angle, fixed_t move, fixed_t *outX, fixed_t *outY)
{
	angle >>= ANGLETOFINESHIFT;
	*outX += FixedMul(move, finecosine(angle));
	*outY += FixedMul(move, finesine(angle));
}

#define P_Thrust(mo, angle, move) P_ThrustValues(angle, move, &mo->momx, &mo->momy)

void P_InstaThrust(mobj_t *mo, angle_t angle, fixed_t move)
{
	mo->momx = 0;
	mo->momy = 0;
	P_ThrustValues(angle, move, &mo->momx, &mo->momy);
}

void P_DoSuperTransformation(player_t *player)
{
	player->powers[pw_super] = 1;
	player->powers[pw_sneakers] = TICRATE;
	player->powers[pw_invulnerability] = TICRATE;

	S_StopSong();
	S_StartSong(gameinfo.invincMus, 1, cdtrack_invincibility);
}

void P_DoSuperDetransformation(player_t *player)
{
	player->powers[pw_super] = 0;
	player->powers[pw_sneakers] = 0;
	player->powers[pw_invulnerability] = 0;
	
	P_RestoreMusic(player);
}

static void P_InnerCheckFloatbobPlatforms(player_t *player, sector_t *sector)
{
	if (sector->fofsec < 0 || sector->heightsec < 0)
		return;

	if (!(sector->flags & SF_FLOATBOB))
		return;

	sector_t *fofsec = I_TO_SEC(sector->fofsec);
	if (P_MobjFlip(player->mo) < 0)
	{
		if (D_abs(fofsec->floorheight - (player->mo->z + (player->mo->theight << FRACBITS))) > D_abs(player->mo->momz))
			return;
	}
	else
	{
		if (D_abs(fofsec->ceilingheight - player->mo->z) > D_abs(player->mo->momz))
			return;
	}

	// Trigger a bounce
	EV_BounceSector(fofsec, sector, -player->mo->momz, sector->heightsec);
}

static void P_CheckFloatbobPlatforms(player_t *player)
{
	if (P_MobjFlip(player->mo)*player->mo->momz >= 0)
		return;
	
	for (int i = 0; i < player->num_touching_sectors; i++)
	{
		sector_t *sector = I_TO_SEC(player->touching_sectorlist[i]);
		P_InnerCheckFloatbobPlatforms(player, sector);
	}

	P_InnerCheckFloatbobPlatforms(player, SS_SECTOR(player->mo->isubsector));
}

static void P_InnerCheckTouchingSectorSpecials(player_t *player, sector_t *sector)
{
	if (sector->special == 9 && player->mo->z == sector->floorheight)
	{
		sector_t *redButton = I_TO_SEC(P_FindSectorWithTag(105, -1));
		sector_t *blueButton = I_TO_SEC(P_FindSectorWithTag(106, -1));
		sector_t *yellowButton = I_TO_SEC(P_FindSectorWithTag(107, -1));
		const fixed_t depressedHeight = 968*FRACUNIT;
		const fixed_t unpressedHeight = 1000*FRACUNIT;

		// First, reset all of them
		redButton->special = 0;
		blueButton->special = 0;
		yellowButton->special = 0;

		angle_t showIndicator = 0;

		if (sector->tag == 106) // blue button
		{
			showIndicator = 5;

			floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
			P_AddThinker (&floor->thinker);
			floor->thinker.function = T_MoveFloor;
			floor->type = raiseFloor;
			floor->crush = true;
			floor->direction = 1;
			floor->sector = redButton;
			floor->speed = 4*FRACUNIT;
			floor->floordestheight = unpressedHeight >> FRACBITS;

			redButton->special = 9;
		}
		else if (sector->tag == 105) // red button
		{
			showIndicator = 7;

			floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
			P_AddThinker (&floor->thinker);
			floor->thinker.function = T_MoveFloor;
			floor->type = raiseFloor;
			floor->crush = true;
			floor->direction = 1;
			floor->sector = yellowButton;
			floor->speed = 4*FRACUNIT;
			floor->floordestheight = unpressedHeight >> FRACBITS;

			yellowButton->special = 9;
		}
		else if (sector->tag == 107) // yellow button
		{
			showIndicator = 6;

			floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
			P_AddThinker (&floor->thinker);
			floor->thinker.function = T_MoveFloor;
			floor->type = raiseFloor;
			floor->crush = true;
			floor->direction = 1;
			floor->sector = blueButton;
			floor->speed = 2*FRACUNIT;
			floor->floordestheight = unpressedHeight >> FRACBITS;

			blueButton->special = 9;
		}

		// Depress the button
		floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
		P_AddThinker (&floor->thinker);
		floor->thinker.function = T_MoveFloor;
		floor->type = lowerFloor;
		floor->crush = true;
		floor->direction = -1;
		floor->sector = sector;
		floor->speed = 4*FRACUNIT;
		floor->floordestheight = depressedHeight >> FRACBITS;

		for (mobj_t *node = mobjhead.next; node != (void*)&mobjhead; node = node->next)
		{
			if (node->type != MT_LOCKONINF)
				continue;

			if (node->angle == showIndicator)
				node->flags2 &= ~MF2_DONTDRAW;
			else
				node->flags2 |= MF2_DONTDRAW;
		}

		// Raise the ceiling
		ceiling_t *ceiling = Z_Calloc (sizeof(*ceiling), PU_LEVSPEC);
		P_AddThinker (&ceiling->thinker);
		ceiling->thinker.function = T_MoveCeiling;
		ceiling->sector = I_TO_SEC(P_FindSectorWithTag(104, -1));
		ceiling->crush = false;
		ceiling->direction = 1; // Up
		ceiling->type = raiseCeiling;
		ceiling->upspeed = 3*FRACUNIT;
		ceiling->topheight = 1084 + 128;
		S_StartSound(NULL, sfx_doord1);

		ceiling = Z_Calloc (sizeof(*ceiling), PU_LEVSPEC);
		P_AddThinker (&ceiling->thinker);
		ceiling->thinker.function = T_MoveCeiling;
		ceiling->sector = I_TO_SEC(P_FindSectorWithTag(104, -1));
		ceiling->crush = false;
		ceiling->direction = -1; // Down
		ceiling->type = raiseCeiling;
		ceiling->downspeed = 12*FRACUNIT;
		ceiling->bottomheight = 1084;
		ceiling->delayTimer = 4*TICRATE;
		ceiling->sfxOnFinish = sfx_doorc2;
		ceiling->sector->specialdata = LPTR_TO_SPTR_NN(ceiling);
	}
	else if (sector->fofsec >= 0 && (sector->flags & SF_CRUMBLE))
	{
		sector_t *fofsec = I_TO_SEC(sector->fofsec);

		if (!fofsec->specialdata && player->mo->z == fofsec->ceilingheight)
		{
			if (gamemapinfo.mapNumber == 11 && fofsec->tag == 96)
			{
				// Castle Eggman 2 intro
				// Find sectors with tags 41, 60, and 92
				sector_t *targetsec = I_TO_SEC(P_FindSectorWithTag(41, -1));
				if (targetsec)
					EV_DoCrumble(I_TO_SEC(targetsec->fofsec), targetsec, player, P_Random() & 7, cez2Crumble);
				targetsec = I_TO_SEC(P_FindSectorWithTag(60, -1));
				if (targetsec)
					EV_DoCrumble(I_TO_SEC(targetsec->fofsec), targetsec, NULL, P_Random() & 7, cez2Crumble);
				targetsec = I_TO_SEC(P_FindSectorWithTag(92, -1));
				if (targetsec)
					EV_DoCrumble(I_TO_SEC(targetsec->fofsec), targetsec, NULL, P_Random() & 7, cez2Crumble);
			}
			else
			{
				EV_DoCrumble(I_TO_SEC(sector->fofsec), sector, player, 0, crumbleNoRespawn);
			}
		}
	}
}

static void P_CheckTouchingSectorSpecials(player_t *player)
{
	for (int i = 0; i < player->num_touching_sectors; i++)
	{
		sector_t *sector = I_TO_SEC(player->touching_sectorlist[i]);
		P_InnerCheckTouchingSectorSpecials(player, sector);
	}

	P_InnerCheckTouchingSectorSpecials(player, SS_SECTOR(player->mo->isubsector));
}

static void P_InnerCheckConveyor(player_t *player, const sector_t *sector)
{
	boolean convey = false;
	fixed_t convDx = 0;
	fixed_t convDy = 0;

	// Does fofsec >= 0 and fofsec->flags SF_FOF_CONVEYOR?
	if (sector->fofsec >= 0 && (I_TO_SEC(sector->fofsec)->flags & SF_CONVEYOR) && I_TO_SEC(sector->fofsec)->ceilingheight == player->mo->z)
	{
		const sector_t *fofsec = I_TO_SEC(sector->fofsec);
		const scrollflat_t *scrollflat = SPTR_TO_LPTR(fofsec->specialdata);

		if (scrollflat && scrollflat->ctrlLine)
		{
			const mapvertex_t *v1 = &vertexes[scrollflat->ctrlLine->v1];
			const mapvertex_t *v2 = &vertexes[scrollflat->ctrlLine->v2];

			convDx = ((fixed_t)(v2->x - v1->x)) << (FRACBITS+1);
			convDy = ((fixed_t)(v2->y - v1->y)) << (FRACBITS+1);
			convey = true;
		}
	}

	if ((sector->flags & SF_CONVEYOR) && sector->floorheight == player->mo->z) // Regular sector floor has conveyor belt
	{
		const scrollflat_t *scrollflat = SPTR_TO_LPTR(sector->specialdata);

		if (scrollflat && scrollflat->ctrlLine)
		{
			const mapvertex_t *v1 = &vertexes[scrollflat->ctrlLine->v1];
			const mapvertex_t *v2 = &vertexes[scrollflat->ctrlLine->v2];

			convDx = ((fixed_t)(v2->x - v1->x)) << (FRACBITS+1);
			convDy = ((fixed_t)(v2->y - v1->y)) << (FRACBITS+1);
			convey = true;
		}
	}

	if (convey)
	{
		player->mo->momx = REALMOMX(player) + convDx;
		player->mo->momy = REALMOMY(player) + convDy;
		player->cmomx = convDx;//FixedMul(convDx, 58368);
		player->cmomy = convDy;//FixedMul(convDy, 58368);
		player->onconveyor = 4;
	}
}

static void P_CheckConveyors(player_t *player)
{
	if (P_MobjFlip(player->mo)*player->mo->momz != 0)
		return;

	for (int i = 0; i < player->num_touching_sectors; i++)
	{
		const sector_t *sector = I_TO_SEC(player->touching_sectorlist[i]);
		P_InnerCheckConveyor(player, sector);
	}

	P_InnerCheckConveyor(player, SS_SECTOR(player->mo->isubsector));
}

void P_RestoreMusic(player_t *player)
{
	if (player->exiting)
		return;

	if (player->powers[pw_invulnerability] > 1 && player->powers[pw_extralife] <= 1)
		S_StartSong(gameinfo.invincMus, 0, cdtrack_invincibility);
	else if (player->powers[pw_sneakers] > 1)
		S_StartSong(gameinfo.sneakerMus, 0, cdtrack_sneakers);
	else if (!(player->powers[pw_extralife] > 1))
	{
		int music = gamemapinfo.musicLump;
		if (music <= 0)
			music = S_SongForMapnum(gamemapinfo.mapNumber);
		S_StartSong(music, 1, gamemapinfo.mapNumber);
	}
}

boolean P_IsReeling(player_t *player)
{
	return player->mo->state == mobjinfo[player->mo->type].painstate && player->powers[pw_flashing];
}

void P_ResetPlayer(player_t *player)
{
	player->pflags &= ~PF_ONGROUND;
	player->pflags &= ~PF_SPINNING;
	player->pflags &= ~PF_STARTJUMP;
	player->pflags &= ~PF_JUMPED;
	player->pflags &= ~PF_THOKKED;
	player->pflags &= ~PF_ELEMENTALBOUNCE;
	player->pflags &= ~PF_MACESPIN;
	player->pflags &= ~PF_MACEHANG;
	player->homingTimer = 0;
	player->onconveyor = 0;
	player->cmomx = player->cmomy = 0;
}

void P_PlayerRingBurst(player_t *player, int damage)
{
	int i;
	uint8_t num_rings = player->health - 1;

	player->lossCount = 0; // Disable quicker fading rings for now.

	if (num_rings > 32) // Cap # of rings at 32
		num_rings = 32;

	for (i = 0; i < num_rings; i++)
	{
		angle_t fa = (P_Random() << 5) & FINEMASK;
		fa <<= ANGLETOFINESHIFT;
		mobj_t *mo = P_SpawnMobj(player->mo->x, player->mo->y, player->mo->z, MT_FLINGRING);

		mo->threshold = (8-player->lossCount)*TICRATE;

		// Make rings spill out around the player in 16 directions like SA, but spill like Sonic 2.
		// Technically a non-SA way of spilling rings. They just so happen to be a little similar.
		fixed_t spd;
		if (i > 15)
		{
			spd = 1*FRACUNIT + (FRACUNIT/2);

			P_SetObjectMomZ(mo, 5*FRACUNIT, false);

			if (i & 1)
				P_SetObjectMomZ(mo, 5*FRACUNIT, true);
		}
		else
		{
			spd = 1*FRACUNIT;

			P_SetObjectMomZ(mo, 4*FRACUNIT, false);

			if (i & 1)
				P_SetObjectMomZ(mo, 4*FRACUNIT, true);
		}

		P_Thrust(mo, fa, spd);
	}

	player->lossCount += 2;

	if (player->lossCount > 6)
		player->lossCount = 6;
}

void P_GivePlayerRings(player_t *player, int num_rings)
{
	player->health += num_rings;

	if (player->health > 999)
		player->health = 999;

	if ((player->mo->health < 101 && player->health >= 101 && !player->xtralife)
		|| (player->mo->health < 201 && player->health >= 201 && player->xtralife < 2))
	{
		player->lives++;
		S_StopSong();
		S_StartSong(gameinfo.xtlifeMus, 0, cdtrack_xtlife);
		player->powers[pw_extralife] = EXTRALIFETICS + 1;
		player->xtralife++;
	}
	
	if (player->health >= 256)
		player->mo->health = 255;
	else
		player->mo->health = player->health; // We are limited to mobj_t byte size
}

/*============================================================================= */
void P_PlayerMove(mobj_t *mo)
{
	fixed_t momx, momy;
	pslidemove_t sm;
	ptrymove_t tm;

	momx = (mo->momx >> 2);
	momy = (mo->momy >> 2);

	sm.slidething = mo;

	P_SlideMove(&sm);

	if (sm.slidex == mo->x && sm.slidey == mo->y)
		return;

	if (P_TryMove(&tm, mo, sm.slidex, sm.slidey))
		return;

	if (momx > MAXMOVE)
		momx = MAXMOVE;
	if (momx < -MAXMOVE)
		momx = -MAXMOVE;
	if (momy > MAXMOVE)
		momy = MAXMOVE;
	if (momy < -MAXMOVE)
		momy = -MAXMOVE;

	/* something fucked up in slidemove, so stairstep */

	if (P_TryMove(&tm, mo, mo->x, mo->y + momy))
	{
		mo->momx = 0;
		mo->momy = momy;
		return;
	}

	if (P_TryMove(&tm, mo, mo->x + momx, mo->y))
	{
		mo->momx = momx;
		mo->momy = 0;
		return;
	}

	mo->momx = mo->momy = 0;
}

/*
===================
=
= P_PlayerXYMovement
=
===================
*/

void P_PlayerXYMovement(mobj_t *mo)
{
	player_t *player = &players[mo->player - 1];

	if (!(player->pflags & PF_MACESPIN))
		P_PlayerMove(mo);

	fixed_t speed = P_AproxDistance(REALMOMX(player), REALMOMY(player));
	const angle_t speedDir = R_PointToAngle2(0, 0, REALMOMX(player), REALMOMY(player));
	const fixed_t top = (player->pflags & PF_SPINNING) ? 80 * FRACUNIT : 30 *FRACUNIT;

	if (speed > top) // Speed cap
	{
		const fixed_t diff = speed - top;
		const angle_t opposite = speedDir - ANG180;

		mo->momx = REALMOMX(player);
		mo->momy = REALMOMY(player);
		P_Thrust(player->mo, opposite, diff);
		mo->momx += player->cmomx;
		mo->momy += player->cmomy;
	}
	else if (player->powers[pw_flashing] != FLASHINGTICS && mo->z <= mo->floorz) // Friction
	{
		const fixed_t frc = (player->pflags & PF_SPINNING) ? FRACUNIT >> 2 : FRACUNIT * 1;
		
		if (speed > STOPSPEED)
		{
			if (!(player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL)))
			{
				if (speed >= frc)
				{
					fixed_t newSpeedX = 0;
					fixed_t newSpeedY = 0;
					
					if (mo->z > mo->floorz)
						P_ThrustValues(speedDir, -frc / 2, &newSpeedX, &newSpeedY);
					else
						P_ThrustValues(speedDir, -frc, &newSpeedX, &newSpeedY);

					mo->momx += newSpeedX;
					mo->momy += newSpeedY;
				}
				else
				{
					mo->momx = player->cmomx + FixedMul(REALMOMX(player), FRACUNIT - (STOPSPEED*2));
					mo->momy = player->cmomy + FixedMul(REALMOMY(player), FRACUNIT - (STOPSPEED*2));
				}
			}
		}
		else if (!(player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL)))
		{
			mo->momx = player->cmomx;
			mo->momy = player->cmomy;
		}
	}
}

/*
===============
=
= P_PlayerZMovement
=
===============
*/

void P_PlayerZMovement(mobj_t *mo)
{
	player_t *player = &players[mo->player - 1];
	const fixed_t gravity = (player->pflags & PF_VERTICALFLIP) ? -GRAVITY : GRAVITY;

	if (player->pflags & PF_MACESPIN)
		return;

	/* */
	/* adjust height */
	/* */
	mo->z += mo->momz;

	if (player->playerstate == PST_DEAD)
	{
		if (player->pflags & PF_UNDERWATER)
			mo->momz -= gravity / 2 / 3;
		else
			mo->momz -= gravity / 2;
		return;
	}

	/* */
	/* clip movement */
	/* */
	if (mo->z <= mo->floorz)
	{ /* hit the floor */
		if (mo->momz < 0)
		{
			mo->momz = 0;

			if (!(player->pflags & PF_VERTICALFLIP))
				P_PlayerHitFloor(player);
		}
		mo->z = mo->floorz;
	}
	else
	{
		if (player->pflags & PF_UNDERWATER)
			mo->momz -= gravity / 2 / 3;
		else
			mo->momz -= gravity / 2;
	}

	if (mo->z + (mo->theight << FRACBITS) > mo->ceilingz)
	{ /* hit the ceiling */
		if (mo->momz > 0)
			mo->momz = 0;

		if (player->pflags & PF_VERTICALFLIP)
			P_PlayerHitFloor(player);
			
		mo->z = mo->ceilingz - (mo->theight << FRACBITS);
	}

	if (mo->state == S_PLAY_SPRING && mo->momz < 0)
	{
		if (player->pflags & PF_SPRINGSHELL)
		{
			player->pflags &= ~PF_SPRINGSHELL;
			player->pflags &= ~PF_THOKKED;
			P_SetMobjState(player->mo, S_PLAY_ATK1);
			player->pflags |= PF_JUMPED;
		}
		else
			P_SetMobjState(mo, S_PLAY_FALL1);
	}
}

/*
================
=
= P_PlayerMobjThink
=
================
*/

void P_PlayerMobjThink(mobj_t *mobj)
{
	player_t *player = &players[mobj->player - 1];
	const state_t *st;
	int state;

	P_CheckConveyors(player);

	// Make sure player shows dead
	if (mobj->health == 0)
	{
		if (player->pflags & PF_DROWNED)
			P_SetMobjState(mobj, S_PLAY_DROWN);
		else
			P_SetMobjState(mobj, S_PLAY_DIE);

		mobj->flags2 &= ~MF2_DONTDRAW;
		P_PlayerZMovement(mobj);
		if (mobj->z < mobj->floorz - 1024*FRACUNIT)
			mobj->flags2 |= MF2_DONTDRAW;
		return;
	}

	/* */
	/* momentum movement */
	/* */
	if (player->mo->momx || player->mo->momy)
	{
		player->num_touching_sectors = 0;
		P_PlayerXYMovement(mobj);
	}
	else if (!(mobj->flags & MF_NOCLIP))
 		P_PlayerCheckForStillPickups(mobj);

	P_CheckFloatbobPlatforms(player);

	P_CheckTouchingSectorSpecials(player);

	if ((mobj->z != mobj->floorz) || mobj->momz)
		P_PlayerZMovement(mobj);

	P_MobjCheckWater(mobj);

	/* */
	/* cycle through states, calling action functions at transitions */
	/* */
	if (mobj->tics == -1)
		return; /* never cycle */

	mobj->tics--;

	if (mobj->tics > 0)
		return; /* not time to cycle yet */

	state = states[mobj->state].nextstate;
	st = &states[state];

	mobj->state = state;
	mobj->tics = st->tics;

	if (mobj->state >= S_PLAY_FALL1 && mobj->state <= S_PLAY_FALL2)
	{
		const fixed_t absmomz = D_abs(mobj->momz);
		if (absmomz < (20 << FRACBITS))
			mobj->tics = 3;
		else if (absmomz < (30 << FRACBITS))
			mobj->tics = 2;
		else
			mobj->tics = 1;
	}
	else if (mobj->state >= S_PLAY_ATK1 && mobj->state <= S_PLAY_ATK5)
	{
		if (player->speed > (13 << FRACBITS))
			mobj->tics = 1;
		else
			mobj->tics = 2;
	}
	else if (P_IsObjectOnGround(mobj))
	{
		if (player->speed >= (25 << FRACBITS) && mobj->state >= S_PLAY_RUN1 && mobj->state <= S_PLAY_RUN8 && !(mobj->state >= S_PLAY_SPD1 && mobj->state <= S_PLAY_SPD4))
			P_SetMobjState(mobj, S_PLAY_SPD1);

		if (mobj->state >= S_PLAY_RUN1 && mobj->state <= S_PLAY_RUN8)
		{
			if (player->speed > (20 << FRACBITS))
				mobj->tics = 1;
			else if (player->speed > (10 << FRACBITS))
				mobj->tics = 2;
			else if (player->speed > (4 << FRACBITS))
				mobj->tics = 3;
			else
				mobj->tics = 4;
		}
		else if (mobj->state >= S_PLAY_SPD1 && mobj->state <= S_PLAY_SPD4)
		{
			if (player->speed > (44 << FRACBITS))
				mobj->tics = 1;
			else
				mobj->tics = 2;
		}

		if (mobj->state >= S_PLAY_SPD1 && mobj->state <= S_PLAY_SPD4 && player->speed < (25 << FRACBITS))
			P_SetMobjState(mobj, S_PLAY_RUN1);
	}
}

/*============================================================================= */

/*
====================
=
= P_BuildMove
=
====================
*/

void P_BuildMove(player_t *player)
{
	const int buttons = ticbuttons[playernum];
	const int8_t analog_x = ticanalogx[playernum];	// XE-1AP left analog stick, horizontal position.
	const int8_t analog_y = ticanalogy[playernum];	// XE-1AP left analog stick, vertical position.
	//const int8_t analog_t = ticanalogt[playernum];	// XE-1AP throttle position.
	mobj_t *mo;

	{
		player->forwardmove = player->sidemove = 0;

		if (buttons & BT_ACTION_BRAKE) {
			player->pflags |= PF_BRAKE;
		}
		else {
			player->pflags &= ~PF_BRAKE;

			if (buttons & BT_ACTION_GASPEDAL) {
				player->pflags |= PF_GASPEDAL;
			}
			else {
				player->pflags &= ~PF_GASPEDAL;
			}
		}

		if (!(buttons & BT_ACTION_LOOK && button_cheat == 0)) {
			if (analog_y < -0x1F || (analog_y < 0 && (analog_x < -0x1F || analog_x > 0x1F))) {
				// Analog Y position above deadzone, or Y is above center while X is outside deadzone.
				player->forwardmove -= ((FRACUNIT >> 7) * analog_y);
			}
			else if (analog_y > 0x1F || (analog_y > 0 && (analog_x < -0x1F || analog_x > 0x1F))) {
				// Analog Y position below deadzone, or Y is above center while X is outside deadzone.
				player->forwardmove -= (((FRACUNIT >> 7) * analog_y) + (FRACUNIT >> 7));
			}
			else if (buttons & BT_ACTION_UP) {
				player->forwardmove += FRACUNIT;
			}
			else if (buttons & BT_ACTION_DOWN) {
				player->forwardmove -= FRACUNIT;
			}
		}

		if (analog_x < -0x1F || (analog_x < 0 && (analog_y < -0x1F || analog_y > 0x1F))) {
			// Analog X position left of deadzone, or X is above center while Y is outside deadzone.
			player->sidemove += ((FRACUNIT >> 7) * analog_x);
		}
		else if (analog_x > 0x1F || (analog_x > 0 && (analog_y < -0x1F || analog_y > 0x1F))) {
			// Analog X position right of deadzone, or X is above center while Y is outside deadzone.
			player->sidemove += (((FRACUNIT >> 7) * analog_x) + (FRACUNIT >> 7));
		}
		else if (buttons & BT_ACTION_LEFT) {
			player->sidemove -= FRACUNIT;
		}
		else if (buttons & BT_ACTION_RIGHT) {
			player->sidemove += FRACUNIT;
		}
	}

	/* */
	/* if slowed down to a stop, change to a standing frame */
	/* */
	mo = player->mo;

		if (D_abs(REALMOMX(player)) < STOPSPEED && D_abs(REALMOMY(player)) < STOPSPEED && player->forwardmove == 0 && player->sidemove == 0 && (!(player->pflags & PF_GASPEDAL) || (player->pflags & PF_BRAKE)) && !(player->pflags & PF_SPINNING))
		{ /* if in a walking frame, stop moving */
			if (mo->state >= S_PLAY_RUN1 && mo->state <= S_PLAY_RUN8)
				P_SetMobjState(mo, S_PLAY_STND);
		}

	const int delaytime = gamemapinfo.act == 3 ? 2*TICRATE : 3*TICRATE;
	if (leveltime > delaytime)
	{
		if (!(player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL) || player->buttons & BT_ACTION_CAMLEFT || player->buttons & BT_ACTION_CAMRIGHT))
		{
			if (!(REALMOMX(player) > STOPSPEED || REALMOMX(player) < -STOPSPEED || REALMOMY(player) > STOPSPEED || REALMOMY(player) < -STOPSPEED || player->mo->momz > STOPSPEED || player->mo->momz < -STOPSPEED))
				player->stillTimer++;
			else
				player->stillTimer = 0;
		}
		else
			player->stillTimer = 0;
	}
	else if (leveltime > delaytime - TICRATE)
		player->stillTimer++;

	player->buttons = buttons;

	boolean killControls = P_IsReeling(player) || player->justSprung
		|| player->exiting || leveltime < delaytime + TICRATE;

	if (killControls)
	{
		player->forwardmove = player->sidemove = 0;
		player->pflags &= ~PF_GASPEDAL;
		player->pflags |= PF_CONTROLDISABLED;
		player->buttons = 0;
	}
	else {
		player->pflags &= ~PF_CONTROLDISABLED;
	}
}

/*
===============================================================================

						movement

===============================================================================
*/

/*
==================
=
= P_CalcHeight
=
= Calculate the walking / running height adjustment
=
==================
*/

void P_CalcHeight(player_t *player)
{
	player->viewz = player->mo->z + VIEWHEIGHT;

	if (player->viewz > player->mo->ceilingz - 4 * FRACUNIT)
		player->viewz = player->mo->ceilingz - 4 * FRACUNIT;
}

static void P_DoTeeter(player_t *player)
{
	boolean teeter = false;
	const fixed_t tiptop = 24 * FRACUNIT; // Gotta be farther than the step height

	for (int i = 0; i < player->num_touching_sectors; i++)
	{
		const sector_t *sec = I_TO_SEC(player->touching_sectorlist[i]);
		fixed_t floorz = FloorZAtPos(sec, player->mo->z, player->mo->theight << FRACBITS);

		if (floorz < player->mo->floorz - tiptop)
			teeter = true;
	}
/*
	subsector_t *a = R_PointInSubsector(player->mo->x + 5 * FRACUNIT, player->mo->y + 5 * FRACUNIT);
	subsector_t *b = R_PointInSubsector(player->mo->x - 5 * FRACUNIT, player->mo->y + 5 * FRACUNIT);
	subsector_t *c = R_PointInSubsector(player->mo->x + 5 * FRACUNIT, player->mo->y - 5 * FRACUNIT);
	subsector_t *d = R_PointInSubsector(player->mo->x - 5 * FRACUNIT, player->mo->y - 5 * FRACUNIT);
	fixed_t aFloorZ = FloorZAtPos(a->sector, player->mo->z, player->mo->theight << FRACBITS);
	fixed_t bFloorZ = FloorZAtPos(b->sector, player->mo->z, player->mo->theight << FRACBITS);
	fixed_t cFloorZ = FloorZAtPos(c->sector, player->mo->z, player->mo->theight << FRACBITS);
	fixed_t dFloorZ = FloorZAtPos(d->sector, player->mo->z, player->mo->theight << FRACBITS);

	if (aFloorZ < player->mo->floorz - tiptop || bFloorZ < player->mo->floorz - tiptop || cFloorZ < player->mo->floorz - tiptop || dFloorZ < player->mo->floorz - tiptop)
		teeter = true;
*/
	if (teeter)
	{
		if (player->mo->state >= S_PLAY_STND && player->mo->state <= S_PLAY_TAP2)
			P_SetMobjState(player->mo, S_PLAY_TEETER1);
	}
	else if (player->mo->state == S_PLAY_TEETER1 || player->mo->state == S_PLAY_TEETER2)
		P_SetMobjState(player->mo, S_PLAY_STND);
}

void P_ResetScore(player_t *player)
{
	player->scoreAdd = 0;
}

static void P_GivePlayerLives(player_t *player, int lives)
{
	player->lives += lives;

	if (player->lives > 99)
		player->lives = 99;
}

void P_AddPlayerScore(player_t *player, int amount)
{
	int oldScore = player->score;

	// check for extra lives every 50,000 points
	if (player->score > oldScore && player->score % 50000 < amount)
	{
		P_GivePlayerLives(player, (player->score / 50000) - (oldScore / 50000));

		// Start extra life music
		S_StopSong();
		S_StartSong(gameinfo.xtlifeMus, 0, cdtrack_xtlife);
		player->powers[pw_extralife] = EXTRALIFETICS + 1;
	}

	player->score += amount;
}

fixed_t P_GetPlayerSpinHeight()
{
	return FixedMul(mobjinfo[MT_PLAYER].height, 2*FRACUNIT/3);
}

fixed_t P_GetPlayerHeight()
{
	return mobjinfo[MT_PLAYER].height;
}

static void P_DoSpinDash(player_t *player)
{
	const boolean onground = (player->mo->z <= player->mo->floorz);
	const int buttons = player->buttons;
	const int8_t analog_t = ticanalogt[playernum];	// XE-1AP throttle position.

	if (!player->exiting && !(player->mo->state == mobjinfo[player->mo->type].painstate && player->powers[pw_flashing]))
	{
		if (((buttons & BT_ACTION_SPIN) || ((player->pflags & PF_BRAKE) && analog_t < -0x1F)) && player->speed < 5*FRACUNIT && !player->mo->momz && onground && !(player->pflags & PF_USEDOWN) && !(player->pflags & PF_SPINNING))
		{
			P_ResetScore(player);
			if (!spindashPlayerOriented) {
				player->mo->angle = camera.angle;
			}
			player->mo->momx = player->cmomx;
			player->mo->momy = player->cmomy;
			player->pflags |= PF_STARTDASH;
			player->pflags |= PF_SPINNING;
			player->dashSpeed = 1;
			P_SetMobjState(player->mo, S_PLAY_DASH1);
			S_StartSound(player->mo, sfx_s3k_ab);
			player->pflags |= PF_USEDOWN;
			if (player->pflags & PF_VERTICALFLIP)
				player->mo->z = player->mo->ceilingz - P_GetPlayerSpinHeight();
		}
		else if (((buttons & BT_ACTION_SPIN) || analog_t < -0x1F) && (player->pflags & PF_STARTDASH))
		{
			if (player->speed > 5*FRACUNIT)
			{
				player->pflags &= ~PF_STARTDASH;
				player->pflags |= PF_SPINNING;
				P_SetMobjState(player->mo, S_PLAY_DASH1);
				S_StartSound(player->mo, sfx_s3k_3c);
				if (player->pflags & PF_VERTICALFLIP)
					player->mo->z = player->mo->ceilingz - P_GetPlayerSpinHeight();

				return;
			}

			int soundplay = (6*player->dashSpeed) / 60;
			player->dashSpeed++;
			if (player->dashSpeed > 60)
				player->dashSpeed = 60;

			if ((6*player->dashSpeed) / 60 != soundplay)
				S_StartSound(player->mo, sfx_s3k_ab);
		}
		// If not moving up or down, and travelling faster than a speed of four while not holding
		// down the spin button and not spinning.
		// AKA Just go into a spin on the ground, you idiot. ;)
		else if ((buttons & BT_ACTION_SPIN) && !player->mo->momz && onground && player->speed > 5*FRACUNIT && !(player->pflags & PF_USEDOWN) && !(player->pflags & PF_SPINNING))
		{
			P_ResetScore(player);
			player->pflags |= PF_SPINNING;
			P_SetMobjState(player->mo, S_PLAY_ATK1);
			S_StartSound(player->mo, sfx_s3k_3c);
			player->pflags |= PF_USEDOWN;
			if (player->pflags & PF_VERTICALFLIP)
				player->mo->z = player->mo->ceilingz - P_GetPlayerSpinHeight();
		}

		if (onground && (player->pflags & PF_SPINNING) && !(player->pflags & PF_STARTDASH)
			&& player->speed < 5*FRACUNIT)
		{
			if (player->mo->ceilingz - player->mo->floorz < P_GetPlayerHeight())
				P_InstaThrust(player->mo, player->mo->angle, 8*FRACUNIT);
			else
			{
				player->pflags &= ~PF_SPINNING;
				P_SetMobjState(player->mo, S_PLAY_STND);
				player->mo->momx = player->cmomx;
				player->mo->momy = player->cmomy;
				P_ResetScore(player);
				if (player->pflags & PF_VERTICALFLIP)
					player->mo->z = player->mo->ceilingz - P_GetPlayerHeight();
			}
		}

		// Catapult the player from a spindash rev!
		if (onground && !(player->pflags & PF_USEDOWN) && player->dashSpeed && (player->pflags & PF_STARTDASH) && (player->pflags & PF_SPINNING) && analog_t >= -0x1F)
		{
			player->pflags &= ~PF_STARTDASH;
			if (!(player->pflags & PF_BRAKE)) {
				P_InstaThrust(player->mo, player->mo->angle, player->dashSpeed << FRACBITS); // catapult forward ho!!
			}
			S_StartSound(player->mo, sfx_s3k_b6);
			player->dashSpeed = 0;
		}

		if (onground && (player->pflags & PF_SPINNING) && !(player->pflags & PF_STARTDASH)
			&& !(player->mo->state >= S_PLAY_ATK1
			&& player->mo->state <= S_PLAY_ATK5))
			P_SetMobjState(player->mo, S_PLAY_ATK1);

		if (onground && (player->pflags & PF_STARTDASH) && (leveltime & 7))
		{
			fixed_t dustx = player->mo->x;
			fixed_t dusty = player->mo->y;
			P_ThrustValues(player->mo->angle + ANG90 + ANG45, mobjinfo[MT_PLAYER].radius, &dustx, &dusty);

			mobj_t *dust = P_SpawnMobj(dustx, dusty, player->mo->z, MT_GHOST);
			dust->flags2 |= MF2_NARROWGFX;
			P_SetMobjState(dust, S_SPINDUST1);
			P_Thrust(dust, player->mo->angle, -4*FRACUNIT);

			if (player->pflags & PF_VERTICALFLIP)
				dust->z = player->mo->z + (player->mo->theight << FRACBITS) - 8*FRACUNIT;

			dustx = player->mo->x;
			dusty = player->mo->y;
			P_ThrustValues(player->mo->angle - ANG90 - ANG45, mobjinfo[MT_PLAYER].radius, &dustx, &dusty);

			dust = P_SpawnMobj(dustx, dusty, player->mo->z, MT_GHOST);
			dust->flags2 |= MF2_NARROWGFX;
			P_SetMobjState(dust, S_SPINDUST1);
			P_Thrust(dust, player->mo->angle, -4*FRACUNIT);

			if (player->pflags & PF_VERTICALFLIP)
				dust->z = player->mo->z + (player->mo->theight << FRACBITS) - 8*FRACUNIT;
		}
	}
}

void P_PlayerHitFloor(player_t *player)
{
	if (player->pflags & PF_JUMPED)
		player->pflags &= ~PF_SPINNING;

	// A little bit different from PC - if hit the floor while spinning, continue to spin.
	if (!(player->pflags & PF_SPINNING))
	{
		P_ResetScore(player);
		P_SetMobjState(player->mo, S_PLAY_RUN1);
	}

	player->pflags &= ~PF_JUMPED;
	player->pflags &= ~PF_STARTJUMP;
	player->pflags &= ~PF_THOKKED;
	player->pflags &= ~PF_ELEMENTALBOUNCE;

	if (!(player->pflags & PF_SPINNING) && !(player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL)))
	{
		player->mo->momx = REALMOMX(player);
		player->mo->momy = REALMOMY(player);
		player->mo->momx >>= 1;
		player->mo->momy >>= 1;
		player->mo->momx += player->cmomx;
		player->mo->momy += player->cmomy;
	}

	player->homingTimer = 0;
}

static void P_DoJump(player_t *player)
{
	if (player->mo->ceilingz - player->mo->floorz <= (player->mo->theight << FRACBITS) - 1)
		return;

	if (!(player->pflags & PF_SPINNING))
		P_ResetScore(player);

	fixed_t jumpStrength = 12*FRACUNIT;

	player->mo->momz = jumpStrength;

	// Reduce jump strength when underwater
	if (player->pflags & PF_UNDERWATER)
		player->mo->momz = FixedMul(player->mo->momz, 38338/*117/200*/);

	player->mo->z++;

	P_SetMobjState(player->mo, S_PLAY_ATK1);
	player->pflags |= PF_JUMPED;
	player->pflags |= PF_STARTJUMP;

	S_StartSound(player->mo, sfx_s3k_62);
}

#define HOMING_DIST (512*FRACUNIT)

typedef struct
{
	player_t *player;
	mobj_t *closest;
	fixed_t closestDist;
} homingFinder_t;

boolean PIT_LookForTarget(mobj_t *thing, homingFinder_t *hf)
{
	const player_t *player = hf->player;

	if (thing->type == MT_PLAYER)
		return true;

	if (thing->type == MT_HOOK)
	{
		mobj_t *macePoint = thing;

		if ((macePoint->z) > player->mo->z + (player->mo->theight << FRACBITS))
			return true;

		const fixed_t dist = P_AproxDistance3D((macePoint->x) - player->mo->x, (macePoint->y) - player->mo->y, (macePoint->z) - player->mo->z);

		if (dist < hf->closestDist)
		{
			// Well, it's the closest, but is it in front of us?
			angle_t ang = R_PointToAngle2(player->mo->x, player->mo->y, macePoint->x, macePoint->y) - player->mo->angle;

			if (ang > ANG90 && ang < ANG270)
				return true;

			hf->closest = thing;
			hf->closestDist = dist;
		}
	}
	else if (thing->flags & MF_RINGMOBJ)
	{
		if (thing->type == MT_BIGGRABCHAIN || thing->type == MT_SMALLGRABCHAIN
			|| (thing->type >= MT_YELLOWSPRING && thing->type <= MT_REDHORIZ)
			|| (thing->type >= MT_RING_BOX && thing->type <= MT_1UP_BOX))
		{
			ringmobj_t *macePoint = (ringmobj_t*)thing;

			if ((macePoint->z << FRACBITS) > player->mo->z + (player->mo->theight << FRACBITS))
				return true;

			const fixed_t dist = P_AproxDistance3D((macePoint->x << FRACBITS) - player->mo->x, (macePoint->y << FRACBITS) - player->mo->y, (macePoint->z << FRACBITS) - player->mo->z);

			if (dist < hf->closestDist)
			{
				// Well, it's the closest, but is it in front of us?
				angle_t ang = R_PointToAngle2(player->mo->x, player->mo->y, macePoint->x << FRACBITS, macePoint->y << FRACBITS) - player->mo->angle;

				if (ang > ANG90 && ang < ANG270)
					return true;

				hf->closest = thing;
				hf->closestDist = dist;
			}
		}

		return true;
	}

	if (thing->flags & MF_STATIC)
	{
		if (!(thing->flags2 & MF2_SHOOTABLE))
			return true;
	}
	else
	{
		// Enemies and springs only (for now)
		if (!((thing->flags2 & MF2_ENEMY) || (thing->flags2 & MF2_SHOOTABLE)))
			return true;

		// Ignore fretting bosses
		if (thing->flags2 & MF2_FRET)
			return true;

		if (thing->health <= 0)
			return true; // dead
	}

	if (thing->z > player->mo->z + (player->mo->theight << FRACBITS))
		return true;

	const fixed_t dist = P_AproxDistance3D(thing->x - player->mo->x, thing->y - player->mo->y, thing->z - player->mo->z);

	if (dist < hf->closestDist)
	{
		// Well, it's the closest, but is it in front of us?
		angle_t ang = R_PointToAngle2(player->mo->x, player->mo->y, thing->x, thing->y) - player->mo->angle;

		if (ang > ANG90 && ang < ANG270)
			return true;

		hf->closest = thing;
		hf->closestDist = dist;
	}
	return true;
}

boolean P_LookForTarget(player_t *player)
{
	const fixed_t		dist = HOMING_DIST;
	const mobj_t *spot = player->mo;
	int			x,y, xl, xh, yl, yh;
	
	yh = spot->y + dist - bmaporgy;
	yl = spot->y - dist - bmaporgy;
	xh = spot->x + dist - bmaporgx;
	xl = spot->x - dist - bmaporgx;

	if(xl < 0)
		xl = 0;
	if(yl < 0)
		yl = 0;
	if(yh < 0)
		return false;
	if(xh < 0)
		return false;

    xl = (unsigned)xl >> MAPTHINGBLOCKSHIFT;
	xh = (unsigned)xh >> MAPTHINGBLOCKSHIFT;
	yl = (unsigned)yl >> MAPTHINGBLOCKSHIFT;
	yh = (unsigned)yh >> MAPTHINGBLOCKSHIFT;

	if(xh >= tmapwidth)
		xh = tmapwidth - 1;
	if(yh >= tmapheight)
		yh = tmapheight - 1;

	homingFinder_t hf;
	hf.player = player;
	hf.closest = NULL;
	hf.closestDist = HOMING_DIST;
	
	for (y=yl ; y<=yh ; y++)
		for (x=xl ; x<=xh ; x++)
			P_BlockThingsIterator(x, y, (blockthingsiter_t)PIT_LookForTarget, &hf);

	if (hf.closest)
	{
		player->mo->target = hf.closest;
		return true;
	}

	return false;
}

static void P_HomingAttack(mobj_t *source, mobj_t *dest)
{
	const fixed_t ns = 30*FRACUNIT;

	if (!dest)
		return;

	if (dest->flags & MF_RINGMOBJ)
	{
		ringmobj_t *macePoint = (ringmobj_t*)dest;
		const fixed_t destx = macePoint->x<<FRACBITS;
		const fixed_t desty = macePoint->y<<FRACBITS;
		const fixed_t destz = macePoint->z<<FRACBITS;

		source->angle = R_PointToAngle2(source->x, source->y, destx, desty);

		fixed_t dist = P_AproxDistance3D(destx - source->x, desty - source->y, destz - source->z);

		if (dist < 1) // Don't divide by zero
			dist = 1;

		source->momx = FixedMul(FixedDiv(destx - source->x, dist), ns);
		source->momy = FixedMul(FixedDiv(desty - source->y, dist), ns);
		source->momz = FixedMul(FixedDiv(destz - source->z, dist), ns);

		return;
	}

	if (dest->health <= 0)
		return;

	source->angle = R_PointToAngle2(source->x, source->y, dest->x, dest->y);

	fixed_t dist = P_AproxDistance3D(dest->x - source->x, dest->y - source->y, dest->z - source->z);

	if (dist < 1) // Don't divide by zero
		dist = 1;

	source->momx = FixedMul(FixedDiv(dest->x - source->x, dist), ns);
	source->momy = FixedMul(FixedDiv(dest->y - source->y, dist), ns);
	source->momz = FixedMul(FixedDiv(dest->z - source->z, dist), ns);
}

static void P_DoJumpStuff(player_t *player)
{
	const int buttons = player->buttons;

	if (buttons & BT_ACTION_JUMP)
	{
		if (!(player->pflags & PF_JUMPDOWN))
		{
			if (player->pflags & PF_MACESPIN)
			{
				player->mo->target = NULL;
				player->pflags &= ~PF_MACESPIN;
				player->mo->momx = FixedMul(player->mo->momx, FRACUNIT + (FRACUNIT >> 1)); // 1.5x
				player->mo->momy = FixedMul(player->mo->momy, FRACUNIT + (FRACUNIT >> 1));

				if (player->pflags & PF_MACEHANG)
				{
					P_DoJump(player);
					player->pflags &= ~PF_MACEHANG;
				}
				else
				{
					player->pflags |= PF_JUMPED;
					player->mo->momz = FixedMul(player->mo->momz, FRACUNIT + (FRACUNIT >> 1));
					player->powers[pw_flashing] = TICRATE >> 2;
				}
			}
			else if (player->mo->state != S_PLAY_PAIN && P_IsObjectOnGround(player->mo) && !P_IsReeling(player))
			{
				P_DoJump(player);
				player->pflags &= ~PF_THOKKED;
				player->pflags &= ~PF_ELEMENTALBOUNCE;
			}
			else if ((player->pflags & PF_JUMPED) && !(player->pflags & PF_THOKKED))
			{
				// Find a nearby enemy.
				if (P_LookForTarget(player))
				{
					player->homingTimer = 2*TICRATE * 2;
					S_StartSound(player->mo, sfx_thok);
					player->pflags &= ~PF_SPINNING;
					player->pflags &= ~PF_STARTDASH;
					player->pflags |= PF_THOKKED;
				}
				else
					S_StartSound(player->mo, sfx_ngskid);
			}
		}

		player->pflags |= PF_JUMPDOWN;
	}
	else
	{
		// If letting go of the jump button while still on ascent, cut the jump height.
		if ((player->pflags & (PF_JUMPED | PF_STARTJUMP)) == (PF_JUMPED | PF_STARTJUMP) && player->mo->momz > 0)
		{
			player->mo->momz >>= 1;
			player->pflags &= ~PF_STARTJUMP;
		}

		player->pflags &= ~PF_JUMPDOWN;

		if ((buttons & BT_ACTION_SPIN) && emeralds >= 127 && !player->powers[pw_super] && player->health > 50)
			P_DoSuperTransformation(player);
	}
}

void P_DoPlayerExit(player_t *player)
{
	if (player->exiting)
		return;

	// Begin the exiting timer so the player doesn't move around
	player->exiting = 1;

	if (gamemapinfo.act == 3)
	{
		// Find the egg capsule, and pop it
		VINT outerNum = P_FindSectorWithTag(254, -1);
		VINT innerNum = P_FindSectorWithTag(255, -1);
		mobj_t *spawnPoint = P_FindFirstMobjOfType(MT_EGGTRAP);

		if (innerNum == -1 || outerNum == -1 || !spawnPoint)
			return;

		sector_t *inner = I_TO_SEC(innerNum);
		sector_t *outer = I_TO_SEC(outerNum);
		spawnPoint->movecount = 1;
		
		floormove_t *floor = Z_Calloc (sizeof(*floor), PU_LEVSPEC);
		P_AddThinker (&floor->thinker);
		inner->specialdata = LPTR_TO_SPTR_NN(floor);
		floor->thinker.function = T_MoveFloor;
		floor->type = eggCapsuleInnerPop;
		floor->crush = false;
		floor->direction = -1;
		floor->sector = inner;
		floor->speed = 2*FRACUNIT;
		floor->floordestheight = 
			(inner->floorheight>>FRACBITS) - 8;

		if (gamemapinfo.mapNumber == 3)
			outer->floorheight -= 64*FRACUNIT;
		else
			outer->floorheight -= 80*FRACUNIT;

		for (int i = 0; i < numsides; i++)
		{
			if (sides[i].sector != outerNum)
				continue;

			// Found a sidedef for outer.
			// Find a linedef so we can also get the back sidedef,
			// which is what we need to change.
			for (int j = 0; j < numlines; j++)
			{
				if (lines[j].sidenum[0] != i)
					continue;

				if (lines[j].sidenum[1] == -1)
					continue;

				// Get the other side
				lines[j].flags &= ~ML_DONTPEGTOP;
				lines[j].flags |= ML_DONTPEGBOTTOM;
				sides[lines[j].sidenum[1]].rowoffset = 96;
			}
		}

		return;		
	}

	// Find the MT_SIGN
	mobj_t *sign = P_FindFirstMobjOfType(MT_SIGN);
	if (!sign)
		return;

	if (sign->state != mobjinfo[sign->type].spawnstate)
		return;

	sign->target = player->mo;
	
	// Chuck it up into the air
	P_SetObjectMomZ(sign, 12*FRACUNIT, false);
	P_SetMobjState(sign, mobjinfo[sign->type].seestate);
	S_StartSound(sign, mobjinfo[sign->type].seesound);
}

fixed_t P_ReturnThrustX(angle_t angle, fixed_t move)
{
	angle >>= ANGLETOFINESHIFT;
	return FixedMul(move, finecosine(angle));
}

fixed_t P_ReturnThrustY(angle_t angle, fixed_t move)
{
	angle >>= ANGLETOFINESHIFT;
	return FixedMul(move, finesine(angle));
}

void P_ReturnThrust(angle_t angle, fixed_t move, fixed_t *thrustX, fixed_t *thrustY)
{
	angle >>= ANGLETOFINESHIFT;
	*thrustX = FixedMul(move, finecosine(angle));
	*thrustY = FixedMul(move, finesine(angle));
}

static angle_t InvAngle(angle_t a)
{
	return (ANGLE_MAX-a)+1;
}

// 0 = no controls, or no movement
// 1 = pressing in direction of movement
// 2 = pressing opposite of movement
VINT ControlDirection(player_t *player)
{
	angle_t controllerdirection, controlplayerdirection;
	angle_t dangle;
	fixed_t tempx = 0, tempy = 0;

	if (!(player->forwardmove || player->sidemove))
		return 0;

	if (!(REALMOMX(player) || REALMOMY(player)))
		return 0;

	camera_t *thiscam = &camera;
	controlplayerdirection = R_PointToAngle2(0, 0, REALMOMX(player), REALMOMY(player));

	// Calculate the angle at which the controls are pointing
	// to figure out the proper mforward and mbackward.
	P_ThrustValues(thiscam->angle, player->forwardmove, &tempx, &tempy);
	P_ThrustValues(thiscam->angle-ANG90, player->sidemove, &tempx, &tempy);

	controllerdirection = R_PointToAngle2(0, 0, tempx, tempy);

	dangle = controllerdirection - controlplayerdirection;

	if (dangle > ANG180) // flip to keep to one side
		dangle = InvAngle(dangle);

	if (dangle > ANG90)
		return 2; // Controls pointing backwards from player

	return 1; // Controls pointing in player's general direction
}

//
// P_SpawnSkidDust
//
// Spawns skid dust.
//
void P_SpawnSkidDust(player_t *player)
{
	const mobj_t *mo = player->mo;
	mobj_t *particle = P_SpawnMobj(mo->x, mo->y, mo->z, MT_DUST);
	P_SetObjectMomZ(particle, FRACUNIT, false);
}

/*
=================
=
= P_MovePlayer
=
=================
*/

void P_MovePlayer(player_t *player)
{
	const int8_t analog_x = ticanalogx[playernum];	// XE-1AP left analog stick, horizontal position.
	const int8_t analog_y = ticanalogy[playernum];	// XE-1AP left analog stick, vertical position.
	const int8_t analog_t = ticanalogt[playernum];	// XE-1AP throttle position.

	if (player->onconveyor == 4 && !P_IsObjectOnGround(player->mo)) // Actual conveyor belt
		player->cmomx = player->cmomy = 0;

	//	player->mo->angle += player->angleturn;
	fixed_t speed = P_AproxDistance(REALMOMX(player), REALMOMY(player));
	player->speed = speed;

	if (player->homingTimer || (player->powers[pw_sneakers] && speed > 20*FRACUNIT))
	{
		mobj_t *ghost = P_SpawnMobj(player->mo->x, player->mo->y, player->mo->z, MT_GHOST);
		P_SetMobjState(ghost, player->mo->state);
		ghost->angle = player->mo->angle;
		ghost->reactiontime = 6;
	}

	/* don't let the player control movement if not onground */
	const boolean onground = (player->mo->z <= player->mo->floorz);

	if (player->pflags & PF_STARTDASH)
		player->mo->angle -= player->sidemove << 9;
	else if (player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL))
	{
		camera_t *thiscam = &camera;
		fixed_t controlX = 0;
		fixed_t controlY = 0;

		P_ThrustValues(thiscam->angle, player->forwardmove, &controlX, &controlY);
		P_ThrustValues(thiscam->angle - ANG90, player->sidemove, &controlX, &controlY);

		angle_t controlAngle = R_PointToAngle2(0, 0, controlX, controlY);

		if (player->pflags & PF_STARTDASH)
		{
			player->mo->angle = controlAngle;
		}
		else if (player->pflags & PF_SPINNING)
		{
			// Gas pedal does not apply here
			if (player->forwardmove || player->sidemove)
			{
				fixed_t acc = FRACUNIT >> 3;
				if (player->pflags & PF_BRAKE) {
					acc = 0;
				}
				if (player->powers[pw_sneakers])
					acc <<= 1;

				if (player->powers[pw_underwater])
					acc >>= 2;

				controlAngle = R_PointToAngle2(0, 0, controlX, controlY);

				player->mo->momx = REALMOMX(player);
				player->mo->momy = REALMOMY(player);
				P_ThrustValues(controlAngle, acc, &player->mo->momx, &player->mo->momy);
				player->mo->momx += player->cmomx;
				player->mo->momy += player->cmomy;
				angle_t moveAngle = R_PointToAngle2(0, 0, REALMOMX(player), REALMOMY(player));
				
				// Clip to current speed
				if (P_AproxDistance(REALMOMX(player), REALMOMY(player)) > speed)
				{
					const fixed_t diff = P_AproxDistance(REALMOMX(player), REALMOMY(player)) - speed;

					player->mo->momx = REALMOMX(player);
					player->mo->momy = REALMOMY(player);
					P_ThrustValues(moveAngle - ANG180, diff, &player->mo->momx, &player->mo->momy);
					player->mo->momx += player->cmomx;
					player->mo->momy += player->cmomy;
				}
			}
		}
		else
		{
			if (player->pflags & PF_GASPEDAL)
			{
				// When pressing a directional control, the gas has quarter influence.
				if (!(player->forwardmove || player->sidemove))
				{
					P_ThrustValues(thiscam->angle/*player->mo->angle*/, FRACUNIT, &controlX, &controlY);
					controlAngle = R_PointToAngle2(0, 0, controlX, controlY);
				}
				else
				{
					P_ThrustValues(thiscam->angle/*player->mo->angle*/, FRACUNIT / 4, &controlX, &controlY);
					controlAngle = R_PointToAngle2(0, 0, controlX, controlY);
				}
			}

			/*		controlX = controlY = 0;
			P_ThrustValues(controlAngle, FRACUNIT, &controlX, &controlY);
			controlX and controlY are now a unit vector */

			/*		P_Thrust(player, thiscam->angle, player->forwardmove);
					P_Thrust(player, thiscam->angle-ANG90, player->sidemove);

					player->mo->angle = R_PointToAngle2(player->mo->x, player->mo->y, player->mo->x + player->mo->momx, player->mo->y + player->mo->momy);*/

			fixed_t acc = 6144 * 4;//FRACUNIT / 2;
			if (player->pflags & PF_BRAKE) {
				acc = 0;
			}
			if (player->powers[pw_sneakers])
				acc <<= 1;
			if (player->powers[pw_underwater])
				acc >>= 2;
	//		angle_t speedDir = R_PointToAngle2(0, 0, player->mo->momx, player->mo->momy);

			if ((player->pflags & PF_BRAKE) && D_abs(REALMOMX(player)) > STOPSPEED && D_abs(REALMOMY(player)) > STOPSPEED) {
				controlAngle ^= 0x80000000;
			}

			if (!(player->pflags & PF_GASPEDAL) && !(player->pflags & PF_JUMPED))
			{
				VINT controlDirection = ControlDirection(player);
				if (controlDirection == 2)
					acc *= 2;
			}

			//		CONS_Printf("Controldirection is %d", controlDirection);

			if (player->pflags & PF_JUMPED)
			{
				player->mo->angle = controlAngle;
			}
			else if (onground && speed > 0)
			{
				// Here we take your current mom and influence it to slowly change to the direction you wish to travel
				// This avoids the feeling of sliding on ice
				fixed_t moveVecX = 0;
				fixed_t moveVecY = 0;
				P_ThrustValues(controlAngle, speed, &moveVecX, &moveVecY);

				if (!(player->pflags & PF_BRAKE))
				{
					if (analog_x < -7) {
						moveVecX += (683 * analog_x) - 21888;
					}
					else if (analog_x > 7) {
						moveVecX += (683 + (683 * analog_x)) - 21888;
					}

					if (analog_y < -0x1F || (analog_y < -0xF && (analog_x < -0x1F || analog_x > 0x1F))) {
						moveVecY -= (683 * analog_y) - 21888;
					}
					else if (analog_y > 0x1F || (analog_y > 0xF && (analog_x < -0x1F || analog_x > 0x1F))) {
						moveVecY -= (683 + (683 * analog_y)) - 21888;
					}
				}

				player->mo->momx = REALMOMX(player);
				player->mo->momy = REALMOMY(player);
				player->mo->momx = FixedMul(player->mo->momx, 28*FRACUNIT);
				player->mo->momy = FixedMul(player->mo->momy, 28*FRACUNIT);
				player->mo->momx += moveVecX;
				player->mo->momy += moveVecY;
				player->mo->momx = FixedDiv(player->mo->momx, 29*FRACUNIT);
				player->mo->momy = FixedDiv(player->mo->momy, 29*FRACUNIT);
				player->mo->momx += player->cmomx;
				player->mo->momy += player->cmomy;

				player->mo->angle = R_PointToAngle2(0, 0, REALMOMX(player), REALMOMY(player));
			}

			if (speed < 10*FRACUNIT)
			{
				fixed_t addAmt = FixedDiv(10*FRACUNIT - speed, 10*FRACUNIT);
				acc = FixedMul(acc, FRACUNIT + addAmt);
	//			CONS_Printf("AddAmt: %d, speed: %d", addAmt, speed >> FRACBITS);
			}

			fixed_t moveVecX = 0;
			fixed_t moveVecY = 0;
			P_ThrustValues(controlAngle, acc, &moveVecX, &moveVecY);

			player->mo->momx = REALMOMX(player) + moveVecX;
			player->mo->momy = REALMOMY(player) + moveVecY;
			player->mo->momx += player->cmomx;
			player->mo->momy += player->cmomy;

	//		CONS_Printf("Acc: %d, MomX: %d, MomY: %d", acc, player->mo->momx >> FRACBITS, player->mo->momy >> FRACBITS);
		}
	}

	if ((player->forwardmove || player->sidemove || (player->pflags & PF_GASPEDAL)) && !(player->pflags & PF_BRAKE) && (player->mo->state >= S_PLAY_STND && player->mo->state <= S_PLAY_TAP2)) {
		P_SetMobjState(player->mo, S_PLAY_RUN1);
	}

	// Make sure you're not teetering when you shouldn't be.
	if ((player->mo->state == S_PLAY_TEETER1 || player->mo->state == S_PLAY_TEETER2) && (REALMOMX(player) || REALMOMY(player) || player->mo->momz))
		P_SetMobjState(player->mo, S_PLAY_STND);

	if (!player->mo->momz &&
		((!(REALMOMX(player) || REALMOMY(player)) && (player->mo->state == S_PLAY_STND || player->mo->state == S_PLAY_TAP1 || player->mo->state == S_PLAY_TAP2 || player->mo->state == S_PLAY_TEETER1 || player->mo->state == S_PLAY_TEETER2))))
		P_DoTeeter(player);

	////////////////////////////
	//SPINNING AND SPINDASHING//
	////////////////////////////

	// If the player isn't on the ground, make sure they aren't in a "starting dash" position.
	if (!onground)
	{
		player->pflags &= ~PF_STARTDASH;
		player->dashSpeed = 0;
	}

	P_DoSpinDash(player);

	P_DoJumpStuff(player);

	// Less height while spinning. Good for spinning under things...?
	if ((player->mo->state == mobjinfo[MT_PLAYER].painstate)
		|| ((player->pflags & PF_SPINNING) || (player->pflags & PF_JUMPED)))
		player->mo->theight = P_GetPlayerSpinHeight() >> FRACBITS;
	else
		player->mo->theight = P_GetPlayerHeight() >> FRACBITS;

	// Check for crushing
	if (player->mo->ceilingz - player->mo->floorz < player->mo->theight << FRACBITS)
	{
		if (!(player->pflags & PF_SPINNING))
		{
			P_ResetScore(player);
			player->pflags |= PF_SPINNING;
			P_SetMobjState(player->mo, S_PLAY_ATK1);
		}
		else
		{
			// TODO: Die!

			if (player->playerstate == PST_DEAD)
				return;
		}
	}

	if ((player->pflags & PF_THOKKED) && player->homingTimer > 0)
	{
		if (player->mo->target)
		{			
			if (player->mo->target->flags & MF_RINGMOBJ)
			{
				if ((player->mo->target->type >= MT_RING_BOX
					&& player->mo->target->type <= MT_1UP_BOX) && !(player->mo->target->flags & MF_SPECIAL))
				{
				}
				else
					P_HomingAttack(player->mo, player->mo->target);
			}
			else if (player->mo->target->health <= 0)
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
			else
				P_HomingAttack(player->mo, player->mo->target);
		}
		else
			player->pflags &= ~PF_THOKKED;
	}

	player->speed = P_AproxDistance(REALMOMX(player), REALMOMY(player));

	// If you're running fast enough, you can create splashes as you run in shallow water.
	if (SS_SECTOR(player->mo->isubsector)->heightsec >= 0)
	{
		const fixed_t watertop = GetWatertopMo(player->mo);

		if (player->mo->z + (player->mo->theight << FRACBITS) >= watertop && player->mo->z <= watertop && (player->speed > (25<<FRACBITS) || (player->pflags & PF_STARTDASH))
			&& leveltime % (TICRATE/6) == 0 && player->mo->momz == 0)
		{
			mobj_t *water = P_SpawnMobj(player->mo->x, player->mo->y, watertop, MT_SPLISH);
			water->flags2 |= MF2_FORWARDOFFSET;
			S_StartSound(water, sfx_wslap);
		}
	}

	// Underwater bubbles
	if (player->pflags & PF_UNDERWATER)
	{
		const fixed_t zh = player->mo->z + FixedDiv(player->mo->theight << FRACBITS, 5*(FRACUNIT/4));

		if (!(P_Random() % 16))
			P_SpawnMobj(player->mo->x, player->mo->y, zh, MT_SMALLBUBBLE);
		else if (!(P_Random() % 96))
			P_SpawnMobj(player->mo->x, player->mo->y, zh, MT_MEDIUMBUBBLE);
	}

	if ((player->buttons & BT_ACTION_SPIN) || ((player->pflags & PF_BRAKE) && analog_t < -0x1F))
	{
		if (!(player->pflags & PF_USEDOWN))
		{
			player->pflags |= PF_USEDOWN;

			if (player->pflags & PF_JUMPED)
			{
				if (player->shield == SH_ARMAGEDDON)
					P_BlackOw(player);
				else if (!(player->pflags & PF_THOKKED) && player->shield == SH_WHIRLWIND)
				{
					player->pflags |= PF_THOKKED;
					player->pflags &= ~(PF_JUMPED|PF_SPINNING|PF_STARTJUMP);
					player->mo->momz = 12*FRACUNIT;
					P_SetMobjState(player->mo, S_PLAY_FALL1);
					S_StartSound(player->mo, sfx_wdjump);
				}
				else if (!(player->pflags & PF_THOKKED) && (player->shield == SH_FORCE2 || player->shield == SH_FORCE1))
				{
					player->pflags |= PF_THOKKED;
					player->mo->momx = player->mo->momy = 0;
					S_StartSound(player->mo, sfx_ngskid);
					mobj_t *ghost = P_SpawnMobj(player->mo->x, player->mo->y, player->mo->z, MT_GHOST);
					ghost->flags2 |= MF2_NARROWGFX;
					P_SetMobjState(ghost, S_FORCESTOP);
				}
				else if (!(player->pflags & PF_ELEMENTALBOUNCE) && player->shield == SH_ELEMENTAL)
				{
					player->pflags |= PF_THOKKED;
					player->pflags |= PF_ELEMENTALBOUNCE;
					player->pflags &= ~PF_SPINNING;
					player->mo->momx = player->mo->momy = 0;
					P_SetObjectMomZ(player->mo, -28*FRACUNIT, false);

					S_StartSound(player->mo, sfx_s3k_43);
				}
			}

			if (player->homingTimer > 0)
			{
				player->homingTimer = 0;
				S_StartSound(player->mo, sfx_ngskid);
			}
		}
	}
	else
		player->pflags &= ~PF_USEDOWN;

	if (onground && !(player->pflags & (PF_JUMPED|PF_SPINNING)))
	{		
		if (player->skidTime)
		{
			// Spawn dust every other tic
			if (player->skidTime & 1)
			{
				P_SpawnSkidDust(player);
			}
		}
		else if (player->skidTime <= 0 && P_AproxDistance(REALMOMX(player), REALMOMY(player)) >= 25 << (FRACBITS-1)
			&& (ControlDirection(player) == 2 || player->pflags & PF_BRAKE))
		{
			// start a skid
			player->skidTime = TICRATE/2;
			S_StartSound(player->mo, sfx_s3k_36);
		}
	}

	if ((player->pflags & PF_ELEMENTALBOUNCE) && player->mo->momz > 0)
		player->pflags &= ~PF_ELEMENTALBOUNCE;

	// Fly cheat
	if (player->buttons & BT_ACTION_CHEAT)
	{
		player->pflags |= PF_VERTICALFLIP;
		player->mo->momz = 8 * FRACUNIT;
	}
	else
		player->pflags &= ~PF_VERTICALFLIP;
}

/*
=================
=
= P_DeathThink
=
=================
*/

void P_DeathThink(player_t *player)
{
	P_CalcHeight(player);

	if (player->deadTimer == 2*TICRATE)
	{
		player->lives--;

		if (player->lives == 0)
			S_StartSong(gameinfo.gameoverMus, false, cdtrack_gameover);
	}

	if (player->lives == 0 && player->deadTimer > 15*TICRATE - (TICRATE/3))
	{
		fadetime = (TICRATE/3) - (15*TICRATE - player->deadTimer);
		if (fadetime > TICRATE/3)
			fadetime = TICRATE/3;
	}

	if (player->lives > 0 && player->deadTimer > 5*TICRATE - (TICRATE/3))
	{
		fadetime = (TICRATE/3) - (5*TICRATE - player->deadTimer);
		if (fadetime > TICRATE/3)
			fadetime = TICRATE/3;
	}

	if (player->deadTimer > 5*TICRATE && player->lives > 0 && player->mo->z < player->mo->floorz)
		player->playerstate = PST_REBORN;
	else if (player->deadTimer > 15*TICRATE && player->lives == 0)
	{
		gameaction = ga_backtotitle;
	}

	player->deadTimer++;
}

/*
=================
=
= P_PlayerThink
=
=================
*/

//
// P_CheckInvincibilityTimer
//
// Restores music from invincibility, and handles invincibility sparkles
//
static void P_CheckInvincibilityTimer(player_t *player)
{
	if (!player->powers[pw_invulnerability])
		return;

	if (leveltime % (TICRATE/6) == 0)
		P_SpawnMobj(player->mo->x, player->mo->y, player->mo->z, MT_IVSP);

	// Resume normal music stuff.
	if (player->powers[pw_invulnerability] == 1)
		P_RestoreMusic(player);
}

//
// P_CheckUnderwaterAndSpaceTimer
//
// Restores music from underwater and space warnings, and handles number generation
//
static void P_CheckUnderwaterAndSpaceTimer(player_t *player)
{
	VINT timeleft = ((player->powers[pw_spacetime]) ? player->powers[pw_spacetime] : player->powers[pw_underwater]) - 1;

	if (player->exiting)
		player->powers[pw_underwater] = player->powers[pw_spacetime] = 0;

	if ((timeleft == 11*TICRATE) // 5
	 || (timeleft ==  9*TICRATE) // 4
	 || (timeleft ==  7*TICRATE) // 3
	 || (timeleft ==  5*TICRATE) // 2
	 || (timeleft ==  3*TICRATE) // 1
	 || (timeleft ==  1*TICRATE)) // 0
	 {
		fixed_t height = (player->pflags & PF_VERTICALFLIP)
		? player->mo->z - 8*FRACUNIT + mobjinfo[MT_DROWNNUMBERS].height
		: player->mo->z + (player->mo->theight << FRACBITS) + 8*FRACUNIT;

		mobj_t *numbermobj = P_SpawnMobj(player->mo->x, player->mo->y, height, MT_DROWNNUMBERS);
		
		timeleft /= (2*TICRATE);

		S_StartSound(player->mo, sfx_dwnind);

		if (timeleft) // Don't waste time setting the state if the time is 0.
			P_SetMobjState(numbermobj, mobjinfo[numbermobj->type].spawnstate+timeleft);

		numbermobj->target = player->mo;
		numbermobj->threshold = 40;
	}
	// Underwater timer runs out
	else if (timeleft == 1)
	{
		player->pflags |= PF_DROWNED;
		P_KillMobj(NULL, player->mo);
	}

	if (!(player->pflags & PF_UNDERWATER) && player->powers[pw_underwater])
	{
		if (player->powers[pw_underwater] <= 12*TICRATE + 1)
			P_RestoreMusic(player);

		player->powers[pw_underwater] = 0;
	}

//	if (player->powers[pw_spacetime] > 1 && !P_InSpaceSector(player->mo))
//		player->powers[pw_spacetime] = 0;

	// Underwater audio cues
	if ((player->powers[pw_underwater] == 25*TICRATE + 1)
		|| (player->powers[pw_underwater] == 20*TICRATE + 1)
		|| (player->powers[pw_underwater] == 15*TICRATE + 1))
		S_StartSound(NULL, sfx_s3k_a9);

	// Drowning music
	if (player->powers[pw_underwater] == 12*TICRATE + 1)
	{
		S_StopSong();
		S_StartSong(gameinfo.drowningMus, 0, cdtrack_drowning);
	}
}

extern int ticphase;
void P_RingMagnet(mobj_t *spot);


// Belongs in p_polyobj.c, which doesn't exist yet...
static void RotateVertex(fixed_t polyCenterX, fixed_t polyCenterY, mapvertex_t *v, angle_t ang)
{
	vertex_t tmp;
	tmp.x = v->x << FRACBITS;
	tmp.y = v->y << FRACBITS;

	tmp.x -= polyCenterX;
	tmp.y -= polyCenterY;

	v->x = (FixedMul(tmp.x, finecosine(ang)) - FixedMul(tmp.y, finesine(ang)) + polyCenterX) >> FRACBITS;
	v->y = (FixedMul(tmp.x, finesine(ang)) + FixedMul(tmp.y, finecosine(ang)) + polyCenterY) >> FRACBITS;
}

void P_PlayerThink(player_t *player)
{
	if (player->pflags & PF_CHANGESECTOR)
		P_ChangeSectorPlayer(player);
emeralds = 127;
	P_PlayerInSpecialSector(player);

	ticphase = 20;
	P_PlayerMobjThink(player->mo);

	ticphase = 21;
	if (IsLevel()) {
		P_BuildMove(player);
	}

	if (player->playerstate == PST_DEAD)
	{
		if (player == &players[consoleplayer])
			P_MoveChaseCamera(player, &camera);
		P_DeathThink(player);
		return;
	}

	/* */
	/* move around */
	ticphase = 22;
	P_MovePlayer(player);

	P_CalcHeight(player);

	if (player == &players[consoleplayer] && gameaction != ga_demoending)
		P_MoveChaseCamera(player, &camera);

	player->onconveyor = 0;

	ticphase = 23;
	ticphase = 24;
	ticphase = 25;
	ticphase = 26;

	if (player->powers[pw_flashing] && player->powers[pw_flashing] < FLASHINGTICS)
		player->powers[pw_flashing]--;

	if (player->powers[pw_flashing] > 0 && player->powers[pw_flashing] < FLASHINGTICS && (gametic & 1))
		player->mo->flags2 |= MF2_DONTDRAW;
	else
		player->mo->flags2 &= ~MF2_DONTDRAW;

#ifdef HIDE_PLAYER
	player->mo->flags2 |= MF2_DONTDRAW;
#endif

	if (player->powers[pw_extralife] > 0)
	{
		player->powers[pw_extralife]--;
		if (player->powers[pw_extralife] == 1)
			P_RestoreMusic(player);
	}

	/* */
	/* counters */
	/* */

	if (player->powers[pw_super])
	{
		if (player->exiting)
			P_DoSuperDetransformation(player);
		else if (leveltime % TICRATE == 0)
		{
			player->health--;

			if (player->health < 255)
				player->mo->health = (uint8_t)player->health;

			if (player->health == 1)
				P_DoSuperDetransformation(player);
		}
	}
	else
	{
		if (player->powers[pw_sneakers])
		{
			player->powers[pw_sneakers]--;
			if (player->powers[pw_sneakers] == 1)
				P_RestoreMusic(player);
		}

		if (player->powers[pw_invulnerability])
			player->powers[pw_invulnerability]--;
	}

	if (player->powers[pw_underwater] && (gamemapinfo.mapNumber < SSTAGE_START || gamemapinfo.mapNumber > SSTAGE_END))
		player->powers[pw_underwater]--;

	if (player->whiteFlash && (leveltime & 1))
		player->whiteFlash--;

	if (player->justSprung)
		player->justSprung--;

	if (player->homingTimer)
		player->homingTimer--;

	if (player->skidTime)
		player->skidTime--;

	if (player->exiting)
		player->exiting++;
	else if (gamemapinfo.mapNumber >= SSTAGE_START && gamemapinfo.mapNumber <= SSTAGE_END
		&& (player->pflags & PF_UNDERWATER))
	{
		gamemapinfo.timeLimit--;
		if (gamemapinfo.timeLimit < 0)
			gamemapinfo.timeLimit = 0;
	}

	if (player->shield == SH_ATTRACT)
		P_RingMagnet(player->mo);
	else if (player->shield == SH_ELEMENTAL)
		player->powers[pw_underwater] = UNDERWATERTICS + 1;

	P_CheckUnderwaterAndSpaceTimer(player);
	P_CheckInvincibilityTimer(player);

	player->mo->momx = REALMOMX(player);
	player->mo->momy = REALMOMY(player);
	player->cmomx = player->cmomy = 0;
}

void R_ResetResp(player_t *p)
{
	int pnum = p - players;
	playerresp_t *resp = &playersresp[pnum];

	D_memset(resp, 0, sizeof(playerresp_t));
	resp->health = 1;
}

void P_RestoreResp(player_t *p)
{
	int pnum = p - players;
	playerresp_t *resp = &playersresp[pnum];

	p->health = resp->health;
}

void P_UpdateResp(player_t *p)
{
	int pnum = p - players;
	playerresp_t *resp = &playersresp[pnum];

	resp->health = p->health;
}
