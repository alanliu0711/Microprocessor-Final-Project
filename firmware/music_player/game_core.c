#include "game_core.h"
#include <string.h>

bool game_valid_header(const uint8_t event[4]) {
    return event[0]==0x48 && event[1]==0x44 && event[2]==0xFD &&
           event[3]>=1U && event[3]<=PLAYER_CHANNELS;
}
bool game_valid_event(const uint8_t event[4]) {
    return event[2]==0U || event[2]==0xFEU || event[2]==0xFFU ||
           (event[2]>=1U && event[2]<=PLAYER_CHANNELS && event[3]<=127U);
}
uint32_t game_event_delay(const uint8_t event[4]) {
    uint16_t delay=((uint16_t)event[0]<<8)|event[1];
    return ((uint32_t)delay*GAME_TEMPO_PERCENT)/100U;
}

static bool note_conflicts(uint8_t note, const uint8_t out[PLAYER_CHANNELS]) {
    for (uint8_t j = 0; j < PLAYER_CHANNELS; ++j) {
        uint8_t x = out[j];
        if (!x) continue;
        uint8_t diff = note >= x ? (uint8_t)(note - x) : (uint8_t)(x - note);
        if (diff <= PLAYER_FOLD_CONFLICT_SEMITONES) return true;
    }
    return false;
}

void player_output_notes(const uint8_t notes[PLAYER_CHANNELS], int8_t transpose,
                         const uint8_t active_notes[PLAYER_CHANNELS],
                         uint8_t out[PLAYER_CHANNELS]) {
    uint8_t cand[PLAYER_CHANNELS];
    for (uint8_t i = 0; i < PLAYER_CHANNELS; ++i) {
        out[i] = 0;
        cand[i] = 0;
        uint8_t note = notes[i];
        if (!note || note > 127U) continue;
        int16_t pitch = (int16_t)note + transpose;
        if (pitch > (int16_t)PLAYER_LOW_NOTE_LIMIT) {
            if (pitch <= (int16_t)PLAYER_LAST_PERIOD_NOTE) out[i] = (uint8_t)pitch;
        } else {
            while (pitch <= (int16_t)PLAYER_LOW_NOTE_LIMIT) pitch += 12;
            cand[i] = (uint8_t)pitch;
        }
    }
    for (uint8_t pass = 0; pass < 2U; ++pass) {
        for (uint8_t i = 0; i < PLAYER_CHANNELS; ++i) {
            uint8_t folded = cand[i];
            if (!folded) continue;
            if (pass == 0U && active_notes[i] != folded) continue;
            if (!note_conflicts(folded, out)) out[i] = folded;
            cand[i] = 0;
        }
    }
}

uint8_t game_target_note(const uint8_t notes[PLAYER_CHANNELS], int8_t transpose, uint8_t low_note) {
    uint8_t melody = notes[0];
    if (!melody || melody > 127U) return 0;
    int16_t pitch = (int16_t)melody + transpose;
    int16_t high_note = low_note + GAME_RANGE_SPAN;
    while (pitch < low_note) pitch += 12;
    while (pitch > high_note) pitch -= 12;
    return (uint8_t)pitch;
}

uint16_t game_note_hz(uint8_t note) {
    /* C4..B4 in milli-Hz, shifted by octaves before rounding. */
    static const uint32_t octave[12] = {
        261626UL,277183UL,293665UL,311127UL,329628UL,349228UL,
        369994UL,391995UL,415305UL,440000UL,466164UL,493883UL
    };
    uint32_t value;
    uint8_t oct;
    if (note < 24U || note > 107U) return 0;
    value = octave[note % 12U]; oct = note / 12U;
    if (oct >= 5U) value <<= (oct - 5U);
    else value >>= (5U - oct);
    return (uint16_t)((value + 500UL) / 1000UL);
}

uint8_t game_pitch_lane_half_steps(uint16_t hz) {
    uint8_t low = GAME_LANE_LOW_NOTE, high = GAME_LANE_HIGH_NOTE;
    uint16_t lower_hz, upper_hz;
    if (hz <= game_note_hz(low)) return 0;
    if (hz >= game_note_hz(high)) return 2U * (high - low);
    while (high - low > 1) {
        uint8_t middle = (uint8_t)((low + high) / 2U);
        if (hz < game_note_hz(middle)) high = middle;
        else low = middle;
    }
    lower_hz = game_note_hz(low);
    upper_hz = game_note_hz(high);
    return (uint8_t)(2U * (low - GAME_LANE_LOW_NOTE) +
        (2U * (hz - lower_hz) + (upper_hz - lower_hz) / 2U) / (upper_hz - lower_hz));
}

uint8_t game_hz_to_note(uint16_t hz) {
    if (!hz) return 0;
    return (uint8_t)(GAME_LANE_LOW_NOTE + (game_pitch_lane_half_steps(hz) + 1U) / 2U);
}

void game_note_name(uint8_t note, char out[GAME_NOTE_NAME_LEN + 1U]) {
    static const char letter[12][3] = {
        "C","C#","D","D#","E","F","F#","G","G#","A","A#","B"
    };
    static const char solfege[12][5] = {
        "DO","DO#","RE","RE#","MI","FA","FA#","SOL","SOL#","LA","LA#","SI"
    };
    uint8_t i = 0, k, pitch;
    if (note >= 12U && note <= 119U) { /* octave 0..8 only */
        pitch = note % 12U;
        for (k = 0; letter[pitch][k]; ++k) out[i++] = letter[pitch][k];
        out[i++] = (char)('0' + note / 12U - 1U);
        out[i++] = ' ';
        for (k = 0; solfege[pitch][k]; ++k) out[i++] = solfege[pitch][k];
    }
    while (i < GAME_NOTE_NAME_LEN) out[i++] = ' ';
    out[GAME_NOTE_NAME_LEN] = 0;
}

char game_grade(uint16_t score, uint16_t targets) {
    uint32_t maximum = (uint32_t)targets * GAME_POINTS_PER_TARGET, percent;
    if (!maximum) return '-';
    if (maximum > GAME_MAX_SCORE) maximum = GAME_MAX_SCORE;
    percent = (uint32_t)score * 100UL / maximum;
    if (percent >= 80U) return 'S';
    if (percent >= 60U) return 'A';
    if (percent >= 40U) return 'B';
    if (percent >= 20U) return 'C';
    return 'D';
}

void game_reset(GameState *g) {
    memset(g, 0, sizeof(*g));
    g->feedback = 3;
}

uint8_t game_note_points(const GameState *g, uint32_t now) {
    uint32_t duration = now - g->started_ms, eligible, credit;
    if (!g->target_hz || duration < GAME_MIN_TARGET_MS || !g->credit_ms) return 0;
    eligible = duration - GAME_ONSET_GRACE_MS;
    credit = g->credit_ms;
    if (g->feedback == 0 && now >= g->last_sample_ms) {
        const uint32_t half_window = PITCH_SAMPLE_COUNT * 500UL / PITCH_SAMPLE_RATE;
        uint32_t tail = now - g->last_sample_ms;
        credit += tail < half_window ? tail : half_window;
    }
    /* A point requires that fraction of the 80% full-credit threshold.
       Split the calculation so long segments cannot overflow the product. */
    const uint16_t divisor = 5U * GAME_POINTS_PER_TARGET;
    const uint32_t whole = eligible / divisor;
    const uint16_t remainder = (uint16_t)(eligible % divisor);
    for (uint8_t points = GAME_POINTS_PER_TARGET; points > 0; --points) {
        uint16_t numerator = 4U * points;
        uint32_t required = whole * numerator +
            ((uint32_t)remainder * numerator + divisor - 1U) / divisor;
        if (credit >= required) return points;
    }
    return 0;
}

static void close_target(GameState *g, uint32_t now) {
    if (!g->target_hz || now - g->started_ms < GAME_MIN_TARGET_MS) return;
    if (g->targets < 65535U) ++g->targets;
    uint8_t points = game_note_points(g, now);
    if (points && g->passed < 65535U) ++g->passed;
    if ((uint32_t)g->score + points > GAME_MAX_SCORE) g->score = GAME_MAX_SCORE;
    else g->score += points;
}

void game_target(GameState *g, uint8_t note, uint32_t now) {
    uint16_t hz;
    if (g->target_note == note) return;
    close_target(g, now);
    g->target_note = note;
    hz = game_note_hz(note);
    g->target_hz = (hz >= (PITCH_MIN_HZ >> 2) && hz <= PITCH_MAX_HZ) ? hz : 0;
    g->started_ms = g->last_sample_ms = now;
    g->credit_ms = 0; g->heard_hz = 0;
    ++g->generation;
    g->feedback = g->target_hz ? 2 : 3;
}

void game_observe(GameState *g, uint16_t hz, uint32_t captured_ms, uint16_t generation) {
    uint32_t delta, age, lower, upper;
    if (generation != g->generation || captured_ms < g->last_sample_ms) return;
    g->heard_hz = hz;
    delta = captured_ms - g->last_sample_ms;
    g->last_sample_ms = captured_ms;
    age = captured_ms - g->started_ms;
    if (!g->target_hz) { g->feedback = 3; return; }
    if (!hz) { g->feedback = 2; return; }
    lower = (uint32_t)g->target_hz * 1000UL / (1000U + GAME_TOLERANCE_PERMILLE);
    upper = (uint32_t)g->target_hz * (1000U + GAME_TOLERANCE_PERMILLE) / 1000UL;
    g->feedback = hz < lower ? -1 : (hz > upper ? 1 : 0);
    if (g->feedback || age <= GAME_ONSET_GRACE_MS) return;
    if (delta > age - GAME_ONSET_GRACE_MS) delta = age - GAME_ONSET_GRACE_MS;
    if (delta > GAME_MAX_CREDIT_MS) delta = GAME_MAX_CREDIT_MS;
    g->credit_ms += delta;
}

void game_finish(GameState *g, uint32_t now) {
    close_target(g, now);
    g->target_note = 0; g->target_hz = 0;
    ++g->generation;
}
