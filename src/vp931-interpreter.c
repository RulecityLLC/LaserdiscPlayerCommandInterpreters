#include <ldp-in/vp931-interpreter.h>

//////////////////

// CALLBACKS THAT MUST BE DEFINED BY CALLER:

void (*g_vp931i_play)() = 0;
void (*g_vp931i_pause)() = 0;
void (*g_vp931i_begin_search)(uint32_t uFrameNumber, VP931_BOOL bAudioSquelchedOnComplete) = 0;
void (*g_vp931i_skip_tracks)(int16_t i16Tracks) = 0;
void (*g_vp931i_skip_to_framenum)(uint32_t uFrameNumber) = 0;
void (*g_vp931i_error)(VP931ErrCode_t code, uint8_t u8Val) = 0;

//////////////////////////////////////////////////////////////

// private state

// the status passed to the most recent vp931i_on_vsync call, so that one-time events (such as a search finishing) can be acted upon
VP931Status_t g_vp931i_last_vsync_status = VP931_SPINNING_UP;

// One-time events noticed by the most recent vp931i_on_vsync call.
VP931_BOOL g_vp931i_bSearchFinished = VP931_FALSE;
VP931_BOOL g_vp931i_bSearchTimedOut = VP931_FALSE;

//////////////////////////////////////////////////////////////

// private methods

uint16_t BCDtoHEX12(const uint8_t *BCD_String)				// Convert player BCD format to 12-bit integer
{
	uint16_t Hex_Value;

	Hex_Value = (uint16_t)(BCD_String[0] & 0x0F) * 100;
	Hex_Value += (BCD_String[1] >> 4) * 10;
	Hex_Value += BCD_String[1] & 0x0F;

	return(Hex_Value);
}

uint32_t BCDtoHEX20(const uint8_t *BCD_String)				// Convert player BCD format to 20-bit integer
{
	uint32_t Hex_Value;

	Hex_Value = (uint32_t)(BCD_String[0] & 0x07) * 10000;	// discard top 5 bits as they are reserved and cannot be part of the picture number
	Hex_Value += (uint32_t)(BCD_String[1] >> 4) * 1000;
	Hex_Value += (uint32_t)(BCD_String[1] & 0x0F) * 100;
	Hex_Value += (BCD_String[2] >> 4) * 10;
	Hex_Value += BCD_String[2] & 0x0F;

	return(Hex_Value);
}

void vp931i_process_cmd(const uint8_t *pCmdBuf, VP931Status_t status)
{
	uint8_t u8HighNibble = (pCmdBuf[0] & 0xF0);

	// more common
	if (pCmdBuf[0] == 0)
	{
		switch (pCmdBuf[1] & 0xF0)
		{
		default:	// unknown
			g_vp931i_error(VP931_ERR_UNKNOWN_CMD_BYTE, pCmdBuf[1]);
			break;
		case 0x00:		// Play
			// Firefox spams the play command.  We need to check the status to make sure we don't get overwhelmed by said spammage.
			switch (status)
			{
			// do nothing in these cases
			default:
			case VP931_SPINNING_UP:
			case VP931_PLAYING:
			case VP931_SEARCHING:
				break;

				// only if we are paused (or had a search error) should we actually send a play command
			case VP931_PAUSED:
			case VP931_ERROR:
				g_vp931i_play();
				break;
			}
			break;
		case 0x20:		// Halt/pause

			// only pause if we aren't already paused.
			// don't spam the pause command (FFR spams this if nothing is plugged into the PIF board)
			if (status != VP931_PAUSED)
			{
				g_vp931i_pause();
			}
			break;
		case 0xE0:		// Jump XXX tracks forward
			{
				uint16_t u16TracksToJumpForward = BCDtoHEX12(&pCmdBuf[1]);
				g_vp931i_skip_tracks(u16TracksToJumpForward);
			}
			break;
		case 0xF0:		// Jump XXX tracks backward
			{
				uint16_t u16TracksToJumpBackward = BCDtoHEX12(&pCmdBuf[1]);
				g_vp931i_skip_tracks(-u16TracksToJumpBackward);
			}
			break;
		case 0x10:		// Reverse play
		case 0x40:		// Slow forward
		case 0x50:		// Slow backward
		case 0xA0:		// Scan forward 75X
		case 0xB0:		// Scan backward 75X
			g_vp931i_error(VP931_ERR_UNSUPPORTED_CMD_BYTE, pCmdBuf[1]);
			break;
		}
	}
	// goto + halt
	else if (u8HighNibble == 0xD0)
	{
		uint32_t uTargetPicNum = BCDtoHEX20(&pCmdBuf[0]);
		g_vp931i_begin_search(uTargetPicNum, VP931_TRUE);
	}
	// goto + play
	else if (u8HighNibble == 0xF0)
	{
		uint32_t uTargetPicNum = BCDtoHEX20(&pCmdBuf[0]);

		// skip won't work unless disc is playing, so if disc is not playing, send a play command before performing the skip
		if (status != VP931_PLAYING)
		{
			g_vp931i_play();
		}

		g_vp931i_skip_to_framenum(uTargetPicNum);
	}
	// else video/audio options
	else if (pCmdBuf[0] == 0x02)
	{
		g_vp931i_error(VP931_ERR_UNSUPPORTED_CMD_BYTE, pCmdBuf[0]);
	}
	// else unknown
	else
	{
		g_vp931i_error(VP931_ERR_UNKNOWN_CMD_BYTE, pCmdBuf[0]);
	}
}

//////////////////////////////////////////////////////////////

void vp931i_on_vsync(const uint8_t *p8CmdBuf, uint8_t u8CmdBytesRecvd, VP931Status_t status)
{
	uint8_t idx = 0;

	// these flags are only true for one vsync, so we clear them by default then set them if this is the one vsync they should be set
	g_vp931i_bSearchFinished = VP931_FALSE;
	g_vp931i_bSearchTimedOut = VP931_FALSE;

	// the real player flags a search that has just arrived at its target
	if ((g_vp931i_last_vsync_status == VP931_SEARCHING) && ((status == VP931_PLAYING) || (status == VP931_PAUSED)))
	{
		g_vp931i_bSearchFinished = VP931_TRUE;
	}

	// The real player has no error state.  The closest thing is a search that times out, which it flags.
	if ((g_vp931i_last_vsync_status != VP931_ERROR) && (status == VP931_ERROR))
	{
		g_vp931i_bSearchTimedOut = VP931_TRUE;
	}

	g_vp931i_last_vsync_status = status;

	// process all command sets of 3 (don't process partial command sets)
	while ((idx+3) <= u8CmdBytesRecvd)
	{
		vp931i_process_cmd(&p8CmdBuf[idx], status);
		idx += 3;	// 3 bytes per command
	}

	u8CmdBytesRecvd = 0;	// ready to receive new commands
}

void vp931i_reset()
{
	// the real player powers up after a reset
	g_vp931i_last_vsync_status = VP931_SPINNING_UP;
	g_vp931i_bSearchFinished = VP931_FALSE;
	g_vp931i_bSearchTimedOut = VP931_FALSE;
}

// The meaning of these bytes comes from disassembling the production VP931 firmware
//  (the 8049 ROM that MAME calls at-6-1_a.bin, which is VD0112.LDA in the Firefox source code).
//
// bytes 0-2: VBI code from line 18 (the real player falls back to line 17 if line 18 is bad).
//	Only picture numbers, lead-in (88FFFF) and lead-out (80EEEE) are passed through; anything else is reported as 000000.
// byte 3: player state.  0x02 = powering up, 0x04 = ready (playing, paused, etc), 0x08 = searching.
//	Bit 0 is set for one field when a search arrives at its target (the real player clears it once the status has been read).
//	Firefox only looks at bits 0x02 and 0x08 (it won't lock to the player's video sync while either is set).
// byte 4: play mode.  0x00 = play forward, 0x01 = play reverse, 0x02 = still (paused),
//	0x60 = track jump forward pending, 0x70 = track jump backward pending.  Firefox ignores this byte.
// byte 5: events since the status was last read (the real player clears it after each read).  Firefox ignores this byte.
//	0x01 = lead-in/lead-out reached, 0x02 = no valid VBI code, 0x03 = no field sync, 0x07 = lost field sync,
//	0x08 = search timed out, 0x10 = command rejected, 0x30 = incomplete command
void vp931i_get_status_bytes(uint32_t u32VBILine18, VP931Status_t status, uint8_t *pDstBuffer)
{
	// no need to & 0xFF because we are assigning bytes
	pDstBuffer[0] = (u32VBILine18 >> 16);
	pDstBuffer[1] = (u32VBILine18 >> 8);
	pDstBuffer[2] = (u32VBILine18);
	pDstBuffer[3] = 0x04;	// ready
	pDstBuffer[4] = 0x00;	// play forward
	pDstBuffer[5] = 0x00;	// no events

	switch (status)
	{
	case VP931_SPINNING_UP:
		// the real player doesn't read the VBI while powering up, so it doesn't report a picture number
		pDstBuffer[0] = 0;
		pDstBuffer[1] = 0;
		pDstBuffer[2] = 0;
		pDstBuffer[3] = 0x02;	// "powering up", firefox will ignore VP931's vsync while this is here
		break;
	case VP931_PAUSED:
		pDstBuffer[4] = 0x02;	// still
		// fall through - intentional: generates smaller machine code
	case VP931_PLAYING:
		// the real player flags a search that has just arrived at its target
		//	(only while playing or paused: if a new search has already started in this field, the new search is reported instead)
		if (g_vp931i_bSearchFinished)
		{
			pDstBuffer[3] |= 1;	// adding search finished bit
		}
		break;
	case VP931_SEARCHING:
		// don't report any frame numbers while searching (to avoid inadvertant behavior)
		// The real player keeps reporting whatever VBI it reads during a search, but Firefox never does a conventional search anyway, so we will leave it here for now.
		pDstBuffer[0] = 0;
		pDstBuffer[1] = 0;
		pDstBuffer[2] = 0;
		pDstBuffer[3] = 0x08;
		// TODO : on fields where the real player jumps tracks during a search, byte 4 is 0x60 (forward) or 0x70 (backward).
		//	Firefox ignores this byte, so we defer implementing it for now
		break;
	default:	// error
		// The real player has no error state.  The closest thing is a search that times out:
		//	it reports 'ready', starts playing, and flags the timeout one time in byte 5.
		if (g_vp931i_bSearchTimedOut)
		{
			pDstBuffer[5] = 0x08;
		}
		break;
	}
}
