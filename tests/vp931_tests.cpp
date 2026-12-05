#include "stdafx.h"
#include "vp931_test_interface.h"

class vp931_test_wrapper
{
public:
	static void play() { m_pInstance->Play(); }
	static void pause() { m_pInstance->Pause(); }
	static void begin_search(uint32_t u32FrameNumber, VP931_BOOL bSquelch) { m_pInstance->BeginSearch(u32FrameNumber, (bSquelch != VP931_FALSE)); }
	static void skip(int16_t iTracks) { m_pInstance->Skip(iTracks); }
	static void skip_to_framenum(uint32_t u32FrameNum) { m_pInstance->SkipToFrameNum(u32FrameNum); }
	static void OnError(VP931ErrCode_t code, uint8_t u8Val) { m_pInstance->OnError(code, u8Val); }

	static void setup(IVP931Test *pInstance)
	{
		m_pInstance = pInstance;
		g_vp931i_play = play;
		g_vp931i_pause = pause;
		g_vp931i_begin_search = begin_search;
		g_vp931i_skip_tracks = skip;
		g_vp931i_skip_to_framenum = skip_to_framenum;
		g_vp931i_error = OnError;
	}

private:
	static IVP931Test *m_pInstance;
};

IVP931Test *vp931_test_wrapper::m_pInstance = 0;

/////////////////////////////////////////////////////////////////

void test_vp931_basic_status()
{
	uint32_t u32VBILine18_1 = 0xf80001;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18_1, VP931_PLAYING, arrTestStatus);

	// now check the value that was read
	TEST_CHECK_EQUAL(0xF8, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x01, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[4]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);
}

TEST_CASE(vp931_basic_status)
{
	test_vp931_basic_status();
}

void test_vp931_seeking()
{
	uint32_t u32VBILine18_1 = 0xf80001;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18_1, VP931_SEARCHING, arrTestStatus);

	// should get a seek status
	TEST_CHECK_EQUAL(0x00, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x08, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[4]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);
}

TEST_CASE(vp931_seeking)
{
	test_vp931_seeking();
}

void test_vp931_paused()
{
	uint32_t u32VBILine18_1 = 0xf80001;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18_1, VP931_PAUSED, arrTestStatus);

	// the real player reports 'ready' (0x04) while paused; byte 4 says it is a still (0x02)
	TEST_CHECK_EQUAL(0xF8, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x01, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x02, arrTestStatus[4]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);
}

TEST_CASE(vp931_paused)
{
	test_vp931_paused();
}

void test_vp931_seek_then_play()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);

	{
		InSequence dummy;
		EXPECT_CALL(mockVP931, Play());
		EXPECT_CALL(mockVP931, SkipToFrameNum(12345));
	}
	
	vp931i_reset();

	cmdbuf[0] = 0xF1;
	cmdbuf[1] = 0x23;
	cmdbuf[2] = 0x45;
	vp931i_on_vsync(cmdbuf, 3, VP931_ERROR);	// make sure we can recover from an error condition
}

TEST_CASE(vp931_seek_then_play)
{
	test_vp931_seek_then_play();
}

void test_vp931_seek_then_play_syi()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);
	
	EXPECT_CALL(mockVP931, SkipToFrameNum(1803));

	vp931i_reset();

	cmdbuf[0] = 0xF0;
	cmdbuf[1] = 0x18;
	cmdbuf[2] = 0x03;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_seek_then_play_syi)
{
	test_vp931_seek_then_play_syi();
}

void test_vp931_seek_no_play()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);
	
	EXPECT_CALL(mockVP931, BeginSearch(12345, true));

	vp931i_reset();

	// cause a seek with a latch to play when seek finishes
	cmdbuf[0] = 0xD1;
	cmdbuf[1] = 0x23;
	cmdbuf[2] = 0x45;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);

	// now call it again with no command but with a 'paused' status; it should _not_ cause a play
	vp931i_on_vsync(NULL, 0, VP931_PAUSED);
}

TEST_CASE(vp931_seek_no_play)
{
	test_vp931_seek_no_play();
}

void test_vp931_skip_forward()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);
	
	EXPECT_CALL(mockVP931, Skip(90));

	vp931i_reset();

	cmdbuf[0] = 0x00;
	cmdbuf[1] = 0xE0;
	cmdbuf[2] = 0x90;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_skip_forward)
{
	test_vp931_skip_forward();
}

void test_vp931_skip_backward()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);
	
	EXPECT_CALL(mockVP931, Skip(-90));

	vp931i_reset();

	cmdbuf[0] = 0x00;
	cmdbuf[1] = 0xF0;
	cmdbuf[2] = 0x90;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_skip_backward)
{
	test_vp931_skip_backward();
}

void test_vp931_pause()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);
	
	EXPECT_CALL(mockVP931, Pause());

	vp931i_reset();

	cmdbuf[0] = 0x00;
	cmdbuf[1] = 0x20;
	cmdbuf[2] = 0x00;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_pause)
{
	test_vp931_pause();
}

void test_vp931_audio_options()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);

	EXPECT_CALL(mockVP931, OnError(VP931_ERR_UNSUPPORTED_CMD_BYTE, 0x02));

	vp931i_reset();

	cmdbuf[0] = 0x02;
	cmdbuf[1] = 0x00;
	cmdbuf[2] = 0x00;
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_audio_options)
{
	test_vp931_audio_options();
}

// Skip forward with a 3-digit BCD value (e.g. 345) exercises both the
// hundreds-place multiplication and the ones-place addition in BCDtoHEX12.
void test_vp931_skip_forward_345()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[3];

	vp931_test_wrapper::setup(&mockVP931);

	EXPECT_CALL(mockVP931, Skip(345));

	vp931i_reset();

	cmdbuf[0] = 0x00;
	cmdbuf[1] = 0xE3;	// tens digit is 3 in high nibble of BCD_String[0]
	cmdbuf[2] = 0x45;	// next two BCD digits: 4 and 5
	vp931i_on_vsync(cmdbuf, 3, VP931_PLAYING);
}

TEST_CASE(vp931_skip_forward_345)
{
	test_vp931_skip_forward_345();
}

// Two commands packed into one vsync buffer must both be processed in order,
// which requires the idx += 3 advance between commands.
void test_vp931_two_commands_in_one_vsync()
{
	MockVP931Test mockVP931;
	uint8_t cmdbuf[6];

	vp931_test_wrapper::setup(&mockVP931);

	{
		InSequence s;
		EXPECT_CALL(mockVP931, Pause());	// first command: pause
		EXPECT_CALL(mockVP931, Skip(50));	// second command: skip forward 50
	}

	vp931i_reset();

	// first command: pause
	cmdbuf[0] = 0x00;
	cmdbuf[1] = 0x20;
	cmdbuf[2] = 0x00;
	// second command: skip forward 50
	cmdbuf[3] = 0x00;
	cmdbuf[4] = 0xE0;
	cmdbuf[5] = 0x50;

	vp931i_on_vsync(cmdbuf, 6, VP931_PLAYING);
}

TEST_CASE(vp931_two_commands_in_one_vsync)
{
	test_vp931_two_commands_in_one_vsync();
}

// Status bytes for PLAYING should contain the VBI line18 split into three
// bytes: high, middle, low.  With a non-zero middle byte, the `>> 8` shift
// is distinguishable from a `<< 8` mutation (which would produce 0).
void test_vp931_status_middle_byte()
{
	uint32_t u32VBILine18 = 0xf81234;	// middle byte = 0x12
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18, VP931_PLAYING, arrTestStatus);

	TEST_CHECK_EQUAL(0xF8, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x12, arrTestStatus[1]);	// middle byte (>> 8)
	TEST_CHECK_EQUAL(0x34, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
}

TEST_CASE(vp931_status_middle_byte)
{
	test_vp931_status_middle_byte();
}

// The real player doesn't read the VBI while powering up, so it reports no picture number (even if one is available).
void test_vp931_spinning_up_status()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18, VP931_SPINNING_UP, arrTestStatus);

	TEST_CHECK_EQUAL(0x00, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x02, arrTestStatus[3]);	// powering up
	TEST_CHECK_EQUAL(0x00, arrTestStatus[4]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);
}

TEST_CASE(vp931_spinning_up_status)
{
	test_vp931_spinning_up_status();
}

// When a search that halts (D-type goto) arrives, the real player reports 0x05 one time, then goes back to 0x04.
void test_vp931_search_complete_then_paused()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);
	vp931i_get_status_bytes(u32VBILine18, VP931_SEARCHING, arrTestStatus);
	TEST_CHECK_EQUAL(0x08, arrTestStatus[3]);

	// next field: the search has arrived
	vp931i_on_vsync(NULL, 0, VP931_PAUSED);
	vp931i_get_status_bytes(u32VBILine18, VP931_PAUSED, arrTestStatus);
	TEST_CHECK_EQUAL(0xF8, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x12, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x34, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x05, arrTestStatus[3]);	// search complete (for this field only)
	TEST_CHECK_EQUAL(0x02, arrTestStatus[4]);	// still
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);

	// asking again in the same field gives the same answer
	vp931i_get_status_bytes(u32VBILine18, VP931_PAUSED, arrTestStatus);
	TEST_CHECK_EQUAL(0x05, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x02, arrTestStatus[4]);

	// next field
	vp931i_on_vsync(NULL, 0, VP931_PAUSED);
	vp931i_get_status_bytes(u32VBILine18, VP931_PAUSED, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);	// back to ready
	TEST_CHECK_EQUAL(0x02, arrTestStatus[4]);
}

TEST_CASE(vp931_search_complete_then_paused)
{
	test_vp931_search_complete_then_paused();
}

// When a search that plays (F-type goto) arrives, the real player reports 0x05 one time, then goes back to 0x04.
void test_vp931_search_complete_then_playing()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);

	// next field: the search has arrived
	vp931i_on_vsync(NULL, 0, VP931_PLAYING);
	vp931i_get_status_bytes(u32VBILine18, VP931_PLAYING, arrTestStatus);
	TEST_CHECK_EQUAL(0x05, arrTestStatus[3]);	// search complete (for this field only)
	TEST_CHECK_EQUAL(0x00, arrTestStatus[4]);	// play forward

	// asking again in the same field gives the same answer
	vp931i_get_status_bytes(u32VBILine18, VP931_PLAYING, arrTestStatus);
	TEST_CHECK_EQUAL(0x05, arrTestStatus[3]);

	// next field
	vp931i_on_vsync(NULL, 0, VP931_PLAYING);
	vp931i_get_status_bytes(u32VBILine18, VP931_PLAYING, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);	// back to ready
}

TEST_CASE(vp931_search_complete_then_playing)
{
	test_vp931_search_complete_then_playing();
}

// A reset in the middle of a search means there is no search to complete.
void test_vp931_reset_forgets_search()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_PAUSED);
	vp931i_get_status_bytes(u32VBILine18, VP931_PAUSED, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
}

TEST_CASE(vp931_reset_forgets_search)
{
	test_vp931_reset_forgets_search();
}

// A reset also forgets a search that has just arrived.
void test_vp931_reset_forgets_search_arrival()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);
	vp931i_on_vsync(NULL, 0, VP931_PAUSED);

	vp931i_reset();

	vp931i_get_status_bytes(u32VBILine18, VP931_PAUSED, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
}

TEST_CASE(vp931_reset_forgets_search_arrival)
{
	test_vp931_reset_forgets_search_arrival();
}

// If a new search starts in the same field that the last one arrived in, the new search is reported
//  (the real player never reports 0x09).
void test_vp931_new_search_in_arrival_field()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);
	vp931i_on_vsync(NULL, 0, VP931_PAUSED);

	vp931i_get_status_bytes(u32VBILine18, VP931_SEARCHING, arrTestStatus);
	TEST_CHECK_EQUAL(0x08, arrTestStatus[3]);
}

TEST_CASE(vp931_new_search_in_arrival_field)
{
	test_vp931_new_search_in_arrival_field();
}

// The real player has no error state.  The closest thing is a search timing out:
//  it reports 'ready' and flags the timeout (0x08 in byte 5) one time.
void test_vp931_error_status()
{
	uint32_t u32VBILine18 = 0xf81234;
	uint8_t arrTestStatus[6];

	vp931i_reset();

	vp931i_on_vsync(NULL, 0, VP931_SEARCHING);

	// next field: the search has failed
	vp931i_on_vsync(NULL, 0, VP931_ERROR);
	vp931i_get_status_bytes(u32VBILine18, VP931_ERROR, arrTestStatus);
	TEST_CHECK_EQUAL(0xF8, arrTestStatus[0]);
	TEST_CHECK_EQUAL(0x12, arrTestStatus[1]);
	TEST_CHECK_EQUAL(0x34, arrTestStatus[2]);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);	// ready (a failed search is not reported as a completed search)
	TEST_CHECK_EQUAL(0x00, arrTestStatus[4]);
	TEST_CHECK_EQUAL(0x08, arrTestStatus[5]);	// search timed out (for this field only)

	// asking again in the same field gives the same answer
	vp931i_get_status_bytes(u32VBILine18, VP931_ERROR, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x08, arrTestStatus[5]);

	// next field
	vp931i_on_vsync(NULL, 0, VP931_ERROR);
	vp931i_get_status_bytes(u32VBILine18, VP931_ERROR, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
	TEST_CHECK_EQUAL(0x00, arrTestStatus[5]);	// already reported

	// recovering from the error is not a completed search either
	vp931i_on_vsync(NULL, 0, VP931_PLAYING);
	vp931i_get_status_bytes(u32VBILine18, VP931_PLAYING, arrTestStatus);
	TEST_CHECK_EQUAL(0x04, arrTestStatus[3]);
}

TEST_CASE(vp931_error_status)
{
	test_vp931_error_status();
}
