#include "../nfc_app_i.h"

#include <dolphin/dolphin.h>
#include "../helpers/mf_ultralight_key_recovery.h"
#include <nfc/helpers/iso14443_crc.h>
#include <nfc/protocols/mf_ultralight/mf_ultralight_poller.h>

// ---- key_recovery ------------------------------------------------------
// Collects the challenges a companion app needs to brute-force a counterfeit UL-C's 3DES key.
// The collection erases that key; everything about why, and the rules for when it is allowed,
// is in mf_ultralight_key_recovery.h.
//
// These budgets pace one loop driven by a human holding a card to an antenna, so they are this
// scene's policy and carry its prefix - unlike the thresholds in mf_ultralight_key_recovery.h,
// which describe the card.

/**
 * @brief Transient failures allowed per step before giving up.
 *
 * Only for errors a steadier hand could fix. A card that answers and refuses is failed at once:
 * retrying it is indistinguishable on screen from "keep the card still" and never succeeds.
 */
#define KEY_RECOVERY_MAX_RETRIES (10)

/**
 * @brief Draw attempts allowed while judging the generator.
 *
 * Bounds attempts, not successes: a card that NAKs every AUTHENTICATE would otherwise sit on
 * "0 of 40" forever. Spending the budget hands the verdict to the gate, which is what turns it
 * into a refusal the user can read.
 */
#define KEY_RECOVERY_PRNG_MAX_ATTEMPTS (60)

/** An answered-but-empty nonce is tolerated this many times per step before it is a refusal. */
#define KEY_RECOVERY_MAX_ZERO_DRAWS (3)

/**
 * @brief How a failure message ends.
 *
 * Which of the two applies is the single most important thing on a failure screen, so they are
 * named once and concatenated at compile time rather than retyped per message.
 */
#define KEY_RECOVERY_TAIL_INTACT  "\nKey NOT erased."
#define KEY_RECOVERY_TAIL_PARTIAL "\nKey is PARTLY ERASED -\nre-run to continue."

typedef enum {
    MfUltralightCRecoveryStepProbe, /**< Read config, check the UID, identify the clone. */
    MfUltralightCRecoveryStepSample, /**< Draw nonces until the generator is judged. */
    MfUltralightCRecoveryStepWipe, /**< Zero the next key page. */
    MfUltralightCRecoveryStepNonce, /**< Sample the nonce for the state just created. */
    MfUltralightCRecoveryStepDone,
    MfUltralightCRecoveryStepFailed,
} MfUltralightCRecoveryStep;

/**
 * @brief Scene state. Written by the NFC worker thread, read by the UI thread.
 *
 * The UI may only read scalar progress fields - step, the counters, chip, failure. Showing a
 * composite such as a nonce or the UID would need synchronisation this deliberately does without.
 *
 * `data` is the part that reaches the disk, and it is committed after every mutation, so the file
 * is never behind this struct except once the run has failed.
 */
struct MfUltralightCRecoveryContext {
    MfUltralightCRecoveryData data;
    MfUltralightCRecoveryStep step;
    MfUltralightCRecoveryChip chip;
    uint8_t uid[ISO14443_3A_MAX_UID_SIZE];
    size_t uid_len;
    size_t nonce_count; /**< Usable draws stored in `nonces`. */
    size_t draw_attempts; /**< Draws tried, successful or not. */
    uint8_t retries; /**< Transient failures of the current step. Reset per step. */
    uint8_t zero_draws; /**< Empty answers in the current step. Reset per step. */
    const char* failure; /**< Set with the step; NULL until something refuses. */
    uint8_t nonces[MF_ULTRALIGHT_C_RECOVERY_PRNG_SAMPLES][MF_ULTRALIGHT_C_RECOVERY_NONCE_SIZE];
};

static void
    nfc_scene_mf_ultralight_key_recovery_fail(MfUltralightCRecoveryContext* ctx, const char* reason) {
    // Not furi_assert: release builds drop it, and that is exactly where a NULL would reach
    // nfc_text_store_set("%s", NULL).
    furi_check(reason);

    ctx->failure = reason;
    // The reason is the whole point of the failure screen, so publish it before the step that
    // sends the UI looking for it.
    __COMPILER_BARRIER();
    ctx->step = MfUltralightCRecoveryStepFailed;
}

/**
 * @brief Move to the next step, clearing the budgets that belong to the one being left.
 *
 * Both budgets are per-step on purpose: a couple of flaky draws while the key is still intact
 * must not spend the patience that the post-wipe steps need, where a lost draw costs a key state
 * that cannot be reproduced.
 */
static void nfc_scene_mf_ultralight_key_recovery_advance(
    MfUltralightCRecoveryContext* ctx,
    MfUltralightCRecoveryStep step) {
    ctx->retries = 0;
    ctx->zero_draws = 0;
    ctx->step = step;
}

/**
 * @brief Is this error worth another field cycle?
 *
 * A card that is gone or slow may be back next cycle. A card that answered and refused - a NAK,
 * a bad CRC, a rejected authentication - will refuse identically forever.
 *
 * Scene policy, not a property of the error: mf_ultralight_process_error() folds collision
 * failures and bad CRCs in with NAKs under MfUltralightErrorProtocol, so no single answer is
 * right for every caller. Here, giving up early is the cheap mistake and retrying forever is the
 * expensive one, because the screen saying "keep the card still" is also saying the key is
 * partly erased.
 */
static bool nfc_scene_mf_ultralight_key_recovery_error_is_transient(MfUltralightError error) {
    return (error == MfUltralightErrorNotPresent) || (error == MfUltralightErrorTimeout);
}

/** Charge a transient failure against the current step's budget, failing once it is spent. */
static void nfc_scene_mf_ultralight_key_recovery_retry(
    MfUltralightCRecoveryContext* ctx,
    const char* give_up_reason) {
    if(++ctx->retries >= KEY_RECOVERY_MAX_RETRIES) {
        nfc_scene_mf_ultralight_key_recovery_fail(ctx, give_up_reason);
    }
}

/**
 * @brief Does the card in the field carry the UID the caller expects?
 *
 * Both the challenge and restore files are keyed by UID, and a counterfeit's whole purpose is to
 * carry someone else's, so the UID in a loaded dump is not evidence about the card on the
 * antenna. Pages 0 and 1 hold it (see mf_ultralight_set_uid), and a READ of page 0 returns both.
 *
 * An unexpected UID length refuses rather than passes. A genuine Ultralight-C is always 7 bytes,
 * but a magic clone is exactly the card that can carry 4 - and these scenes exist for clones, so
 * the length is not a reason to skip the one check standing before the card is modified.
 */
static bool nfc_scene_mf_ultralight_key_recovery_uid_matches(
    const uint8_t* expected_uid,
    size_t expected_uid_len,
    const MfUltralightPageReadCommandData* read) {
    if(expected_uid_len != ISO14443_3A_UID_7_BYTES) return false;

    uint8_t uid[ISO14443_3A_UID_7_BYTES];
    memcpy(uid, read->page[0].data, 3);
    memcpy(uid + 3, read->page[1].data, 4);
    return memcmp(uid, expected_uid, sizeof(uid)) == 0;
}

/** One fingerprint probe. @p append_crc false sends the frame malformed, which is the point. */
static bool nfc_scene_mf_ultralight_key_recovery_probe_frame(
    MfUltralightPoller* poller,
    const uint8_t* cmd,
    size_t cmd_len,
    bool append_crc,
    BitBuffer* tx,
    BitBuffer* rx) {
    bit_buffer_copy_bytes(tx, cmd, cmd_len);
    if(append_crc) iso14443_crc_append(Iso14443CrcTypeA, tx);

    return mf_ultralight_poller_send_frame(poller, tx, rx, MF_ULTRALIGHT_POLLER_STANDARD_FWT_FC) ==
           MfUltralightErrorNone;
}

/**
 * @brief Identify the clone from how it answers two deliberately odd frames.
 *
 * Separate from do_probe() because the two BitBuffers must outlive every path through the
 * probing: there is no early return between the allocations and the frees, and keeping that true
 * is easier when it is the whole of a function rather than the middle of one.
 *
 * Returns its verdict rather than writing through a pointer, and that is load-bearing. It used to
 * take `MfUltralightCRecoveryChip*`, and because neither classifier writes on a negative verdict
 * the parameter was in/out in practice: whatever the caller had already put there survived a card
 * that answered nothing. do_probe() passed `&ctx->chip`, which on a resume holds the value read
 * from the challenge file, so the guard below compared the file's value against itself and
 * passed - on a genuine card wearing the cloned UID as readily as on the clone. A return value
 * cannot be pre-seeded.
 */
static MfUltralightCRecoveryChip
    nfc_scene_mf_ultralight_key_recovery_fingerprint(MfUltralightPoller* poller) {
    MfUltralightCRecoveryChip chip = MfUltralightCRecoveryChipUnknown;
    // Sized for whatever a clone decides to answer, not for the 11 bytes a well-behaved one
    // sends; the whole point of these frames is that the response is undocumented.
    BitBuffer* tx = bit_buffer_alloc(MF_ULTRALIGHT_C_RECOVERY_PROBE_BUFFER_SIZE);
    BitBuffer* rx = bit_buffer_alloc(MF_ULTRALIGHT_C_RECOVERY_PROBE_BUFFER_SIZE);

    // A bare AUTHENTICATE with no CRC: a USCUID-UL answers it with a deliberately wrong CRC
    // whose XOR against the correct one names the variant.
    const uint8_t uscuid_probe[] = {MF_ULTRALIGHT_CMD_AUTH};
    if(nfc_scene_mf_ultralight_key_recovery_probe_frame(
           poller, uscuid_probe, sizeof(uscuid_probe), false, tx, rx)) {
        mf_ultralight_c_recovery_classify_uscuid(
            bit_buffer_get_data(rx), bit_buffer_get_size_bytes(rx), &chip);
    }

    if(chip == MfUltralightCRecoveryChipUnknown) {
        const uint8_t feiju_probe[] = {MF_ULTRALIGHT_CMD_AUTH, 0x2F};
        if(nfc_scene_mf_ultralight_key_recovery_probe_frame(
               poller, feiju_probe, sizeof(feiju_probe), true, tx, rx)) {
            mf_ultralight_c_recovery_classify_feiju(
                bit_buffer_get_data(rx), bit_buffer_get_size_bytes(rx), &chip);
        }
    }

    bit_buffer_free(rx);
    bit_buffer_free(tx);
    return chip;
}

static void nfc_scene_mf_ultralight_key_recovery_do_probe(
    MfUltralightCRecoveryContext* ctx,
    MfUltralightPoller* poller) {
    // Pages 0-1 carry the UID, so this read identifies the card before anything is written.
    MfUltralightPageReadCommandData uid_read = {};
    MfUltralightPageReadCommandData config_read = {};
    MfUltralightError error = mf_ultralight_poller_read_page(poller, 0, &uid_read);

    if(error == MfUltralightErrorNone) {
        if(!nfc_scene_mf_ultralight_key_recovery_uid_matches(ctx->uid, ctx->uid_len, &uid_read)) {
            // Writing here would erase a card the challenge file does not describe, and file its
            // nonces under another card's UID - stranding both.
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx, "Different card than the\nsaved challenges." KEY_RECOVERY_TAIL_INTACT);
            return;
        }

        error =
            mf_ultralight_poller_read_page(poller, MF_ULTRALIGHT_C_CFG_FIRST_PAGE, &config_read);
    }

    if(error != MfUltralightErrorNone) {
        if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
            nfc_scene_mf_ultralight_key_recovery_retry(ctx, "Lost the card." KEY_RECOVERY_TAIL_INTACT);
        } else {
            // The card answered and refused: its config pages are themselves protected. Nothing
            // has been written, and the gate has the message for exactly this.
            FURI_LOG_E(TAG, "Config read refused (error %d)", error);
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx, mf_ultralight_c_recovery_gate_message(MfUltralightCRecoveryGateReadFailed));
        }
        return;
    }

    const MfUltralightCRecoveryChip probed = nfc_scene_mf_ultralight_key_recovery_fingerprint(poller);
    // What this run believes, for the screen and for the file a fresh run writes. The resume
    // guard below deliberately does not read it back - that is the bug this shape replaced.
    ctx->chip = probed;

    // Judged now rather than after the generator test, so an OTP-locked or AUTH0-protected card
    // is refused immediately instead of after dozens of draws.
    const MfUltralightCRecoveryGate config_gate = mf_ultralight_c_recovery_gate_config(
        (const uint8_t*)config_read.page, sizeof(config_read.page));
    if(!mf_ultralight_c_recovery_gate_is_ok(config_gate)) {
        nfc_scene_mf_ultralight_key_recovery_fail(
            ctx, mf_ultralight_c_recovery_gate_message(config_gate));
        return;
    }

    if(ctx->data.wiped_pages > 0) {
        // Resuming. The fingerprint is the only thing that can tell this card apart from a
        // genuine one wearing the same UID, and a genuine card does not answer those probes.
        //
        // Judged on `probed`, never on ctx->chip: the latter was seeded from the file on entry,
        // so comparing it here compared the file against itself and let a card that answered
        // nothing through - which is every genuine card.
        //
        // Both directions of disagreement refuse. A probed Unknown against a file that names a
        // clone is the dangerous one: it is what a genuine card looks like. The other way round
        // cannot happen (the file is written from a probe) but costs nothing to cover.
        if(probed != ctx->data.chip) {
            FURI_LOG_E(
                TAG, "Resumed card fingerprints as %d, file says %d", probed, ctx->data.chip);
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx,
                probed == MfUltralightCRecoveryChipUnknown ?
                    "This card answers nothing.\nA genuine card's key\nwould be destroyed." :
                    "This card is not the\none that was erased.\nRefusing to continue.");
            return;
        }
        // The erase already happened; the only route back is to finish collecting, so the
        // generator is not re-tested. Everything that could still refuse has just run.
        nfc_scene_mf_ultralight_key_recovery_advance(ctx, MfUltralightCRecoveryStepWipe);
        return;
    }

    // An unidentified chip is not a refusal: the generator verdict is what decides, and a clone
    // nobody has fingerprinted yet is still a clone. Giantec in particular cannot be identified
    // without a 7-bit REQA, which the MfUltralightPoller/Iso14443_3aPoller API does not offer
    // (it exists at the Nfc layer, see nfc_iso14443a_poller_trx_short_frame).
    nfc_scene_mf_ultralight_key_recovery_advance(ctx, MfUltralightCRecoveryStepSample);
}

static void nfc_scene_mf_ultralight_key_recovery_do_sample(
    MfUltralightCRecoveryContext* ctx,
    MfUltralightPoller* poller) {
    uint8_t nonce[MF_ULTRALIGHT_C_RECOVERY_NONCE_SIZE];
    ctx->draw_attempts++;
    const MfUltralightError error = mf_ultralight_poller_c_read_auth_nonce(poller, nonce);

    if(error != MfUltralightErrorNone) {
        // A failed draw is left out rather than stored empty: see the note on
        // mf_ultralight_c_recovery_prng_verdict().
        FURI_LOG_W(TAG, "Draw %zu failed (error %d)", ctx->draw_attempts, error);
    } else if(mf_ultralight_c_recovery_nonce_is_zero(nonce)) {
        // The card answered, with zeroes. Storing it would pin the verdict at Inconclusive for
        // the rest of the run and then blame the card's RNG for a draw that was never usable.
        FURI_LOG_E(TAG, "Draw %zu came back all zero", ctx->draw_attempts);
        if(++ctx->zero_draws >= KEY_RECOVERY_MAX_ZERO_DRAWS) {
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx, "Card keeps answering with\nan empty nonce." KEY_RECOVERY_TAIL_INTACT);
            return;
        }
    } else {
        furi_assert(ctx->nonce_count < MF_ULTRALIGHT_C_RECOVERY_PRNG_SAMPLES);
        memcpy(ctx->nonces[ctx->nonce_count++], nonce, sizeof(nonce));
    }

    size_t first_dup = 0;
    const MfUltralightCRecoveryPrng prng =
        mf_ultralight_c_recovery_prng_verdict(ctx->nonces[0], ctx->nonce_count, &first_dup);

    // A repeat settles it, so a weak card is usually judged in a handful of draws. Otherwise the
    // sample has to fill, or the attempt budget run out - bounding attempts rather than
    // successes is what stops a card that never answers from stalling here forever.
    const bool decided = (prng == MfUltralightCRecoveryPrngWeak) ||
                         (ctx->nonce_count >= MF_ULTRALIGHT_C_RECOVERY_PRNG_SAMPLES) ||
                         (ctx->draw_attempts >= KEY_RECOVERY_PRNG_MAX_ATTEMPTS);
    if(!decided) return;

    // Info, not debug: this is the evidence that authorises erasing the key, and the one line
    // worth having from a user reporting that a card behaved unexpectedly. FURI_LOG_D does not
    // survive a release build.
    FURI_LOG_I(
        TAG,
        "Generator verdict %d after %zu draws (%zu usable, repeat at %zu)",
        prng,
        ctx->draw_attempts,
        ctx->nonce_count,
        first_dup);

    const MfUltralightCRecoveryGate gate = mf_ultralight_c_recovery_gate_prng(prng);
    if(!mf_ultralight_c_recovery_gate_is_ok(gate)) {
        nfc_scene_mf_ultralight_key_recovery_fail(ctx, mf_ultralight_c_recovery_gate_message(gate));
        return;
    }

    // The first draw was taken with the key intact, so it is already the challenge for the
    // untouched key - there is no need to spend another field cycle on it.
    mf_ultralight_c_recovery_data_init(
        &ctx->data, ctx->uid, ctx->uid_len, ctx->chip, ctx->nonces[0]);
    if(!mf_ultralight_c_recovery_save(&ctx->data)) {
        nfc_scene_mf_ultralight_key_recovery_fail(
            ctx, "Could not write to\nthe SD card." KEY_RECOVERY_TAIL_INTACT);
        return;
    }
    nfc_scene_mf_ultralight_key_recovery_advance(ctx, MfUltralightCRecoveryStepWipe);
}

static void nfc_scene_mf_ultralight_key_recovery_do_wipe(
    MfUltralightCRecoveryContext* ctx,
    MfUltralightPoller* poller) {
    const MfUltralightPage zero = {};
    const uint8_t page = mf_ultralight_c_recovery_next_key_page(&ctx->data);

    const MfUltralightError error = mf_ultralight_poller_write_page(poller, page, &zero);
    if(error == MfUltralightErrorNone) {
        nfc_scene_mf_ultralight_key_recovery_advance(ctx, MfUltralightCRecoveryStepNonce);
        return;
    }

    // wiped_pages only advances once the matching nonce is recorded, so a failed write leaves
    // the file describing the card exactly as it still is: the page can simply be retried.
    const bool partly_erased = (ctx->data.wiped_pages != 0);

    if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
        nfc_scene_mf_ultralight_key_recovery_retry(
            ctx,
            partly_erased ? "Lost the card." KEY_RECOVERY_TAIL_PARTIAL :
                            "Lost the card." KEY_RECOVERY_TAIL_INTACT);
        return;
    }

    // A NAK is the card refusing the write, not a hand moving: the lock bit and AUTH0 said this
    // page was writable and it is not. Retrying cannot change that.
    FURI_LOG_E(TAG, "Page %02X refused a write (error %d)", page, error);
    nfc_scene_mf_ultralight_key_recovery_fail(
        ctx,
        partly_erased ? "Card refused the write." KEY_RECOVERY_TAIL_PARTIAL :
                        "Card refused the write." KEY_RECOVERY_TAIL_INTACT);
}

static void nfc_scene_mf_ultralight_key_recovery_do_nonce(
    MfUltralightCRecoveryContext* ctx,
    MfUltralightPoller* poller) {
    uint8_t nonce[MF_ULTRALIGHT_C_RECOVERY_NONCE_SIZE];

    // This is the one step where the card is further erased than the file records: do_wipe() has
    // already zeroed the page. That is safe only because re-writing zeroes over an already-zero
    // page is a no-op, so a retry lands on the same key state and the nonce still matches its
    // label. The state itself cannot be reproduced once the next page goes, so an unusable draw
    // must be retried rather than recorded.
    const MfUltralightError error = mf_ultralight_poller_c_read_auth_nonce(poller, nonce);
    if(error != MfUltralightErrorNone) {
        if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
            nfc_scene_mf_ultralight_key_recovery_retry(
                ctx, "Lost the card." KEY_RECOVERY_TAIL_PARTIAL);
        } else {
            FURI_LOG_E(TAG, "Nonce draw refused (error %d)", error);
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx, "Card stopped answering." KEY_RECOVERY_TAIL_PARTIAL);
        }
        return;
    }

    if(mf_ultralight_c_recovery_nonce_is_zero(nonce)) {
        FURI_LOG_E(TAG, "Nonce for key state %u came back all zero", ctx->data.wiped_pages + 1);
        if(++ctx->zero_draws >= KEY_RECOVERY_MAX_ZERO_DRAWS) {
            nfc_scene_mf_ultralight_key_recovery_fail(
                ctx, "Page zeroed but the card\nsent an empty nonce." KEY_RECOVERY_TAIL_PARTIAL);
        }
        return;
    }

    mf_ultralight_c_recovery_data_add_nonce(&ctx->data, nonce);
    if(!mf_ultralight_c_recovery_save(&ctx->data)) {
        nfc_scene_mf_ultralight_key_recovery_fail(
            ctx,
            "Could not save.\nKey is PARTLY ERASED.\nFix the SD card and\nreopen Recover Key.");
        return;
    }

    nfc_scene_mf_ultralight_key_recovery_advance(
        ctx,
        mf_ultralight_c_recovery_is_complete(&ctx->data) ? MfUltralightCRecoveryStepDone :
                                                           MfUltralightCRecoveryStepWipe);
}

static NfcCommand
    nfc_scene_mf_ultralight_key_recovery_worker_callback(NfcGenericEventEx event, void* context) {
    furi_assert(event.poller);
    furi_assert(event.parent_event_data);
    furi_assert(context);

    NfcApp* instance = context;
    MfUltralightCRecoveryContext* ctx = instance->mf_ultralight_c_recovery_context;
    furi_assert(ctx);
    const Iso14443_3aPollerEvent* iso14443_3a_event = event.parent_event_data;

    // Anything but Ready means the card is not usable this cycle. Power-cycling and waiting is
    // the right answer either way: the user is holding a card against an antenna by hand.
    if(iso14443_3a_event->type != Iso14443_3aPollerEventTypeReady) return NfcCommandReset;

    switch(ctx->step) {
    case MfUltralightCRecoveryStepProbe:
        nfc_scene_mf_ultralight_key_recovery_do_probe(ctx, event.poller);
        break;
    case MfUltralightCRecoveryStepSample:
        nfc_scene_mf_ultralight_key_recovery_do_sample(ctx, event.poller);
        break;
    case MfUltralightCRecoveryStepWipe:
        nfc_scene_mf_ultralight_key_recovery_do_wipe(ctx, event.poller);
        break;
    case MfUltralightCRecoveryStepNonce:
        nfc_scene_mf_ultralight_key_recovery_do_nonce(ctx, event.poller);
        break;
    case MfUltralightCRecoveryStepDone:
    case MfUltralightCRecoveryStepFailed:
        break;
    }

    if(ctx->step == MfUltralightCRecoveryStepDone) {
        view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventPollerSuccess);
        return NfcCommandStop;
    }
    if(ctx->step == MfUltralightCRecoveryStepFailed) {
        view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventPollerFailure);
        return NfcCommandStop;
    }

    // Unconditionally: every step that stays put has moved a counter the screen shows, and
    // making the redraw conditional is what left a stalled step looking like a frozen screen.
    view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventWorkerUpdate);

    // Every step wants a fresh field: the nonce generator is only reset by a power cycle, and
    // the collection is meaningless if consecutive draws share one session.
    return NfcCommandReset;
}

static void nfc_scene_mf_ultralight_key_recovery_update_view(NfcApp* instance) {
    MfUltralightCRecoveryContext* ctx = instance->mf_ultralight_c_recovery_context;

    switch(ctx->step) {
    case MfUltralightCRecoveryStepProbe:
        nfc_text_store_set(instance, "\e#Checking the card\e#");
        break;
    case MfUltralightCRecoveryStepSample:
        // Attempts against the attempt bound: a flaky card would otherwise be shown passing a
        // limit it is not measured against.
        nfc_text_store_set(
            instance,
            "\e#Testing the card's RNG\e#\n%zu of %d draws\nKey still intact",
            ctx->draw_attempts,
            KEY_RECOVERY_PRNG_MAX_ATTEMPTS);
        break;
    case MfUltralightCRecoveryStepWipe:
    case MfUltralightCRecoveryStepNonce:
        // This is the only screen shown while the key is being destroyed, so it has to say so:
        // a user who walks away here must not mistake it for the gate having refused.
        // Bold rather than shouted: the line said KEY PARTLY ERASED in capitals because that
        // was the only emphasis a plain string element had. A text box has one that does not
        // cost legibility on a 64-pixel screen.
        nfc_text_store_set(
            instance,
            "%s\n\e#Key partly erased\e#\nCollected %u of %d\n%s",
            mf_ultralight_c_recovery_chip_name(ctx->chip),
            ctx->data.wiped_pages + 1,
            MF_ULTRALIGHT_C_RECOVERY_STEPS,
            ctx->retries ? "Retrying..." : "Keep the card still");
        break;
    case MfUltralightCRecoveryStepDone:
        // Not "the only copy is on the SD card", which this screen used to say and which is
        // false: what the SD card holds is challenges, and the key is in no file anywhere. It
        // has to be computed from them. A user told there is a copy may go looking for it, or
        // may not understand why the app is needed at all. The challenge file's own header has
        // always said this correctly; the screen did not.
        nfc_text_store_set(
            instance,
            "\e#Challenges collected\e#\nThe card's key is gone. These challenges are the only way back to it - crack them offline.");
        break;
    case MfUltralightCRecoveryStepFailed:
        nfc_text_store_set(instance, "%s", ctx->failure);
        break;
    }

    widget_reset(instance->widget);
    // A text box rather than a string element: it renders the \e# markup the lines above use,
    // and it wraps, so a failure string does not have to carry its own line breaks. Full screen,
    // because neither scene draws a button.
    widget_add_text_box_element(
        instance->widget, 0, 0, 128, 64, AlignCenter, AlignCenter, instance->text_store, false);
}

void nfc_scene_mf_ultralight_key_recovery_on_enter(void* context) {
    NfcApp* instance = context;
    // Before anything is erased: the app's hand-back writes into the restore folder over RPC and
    // cannot create it, so the folder has to exist by the time the user reaches that step.
    mf_ultralight_c_recovery_prepare_folders();

    // The firmware allocator zeroes; see the note on pvPortMalloc in furi/core/memmgr.c.
    MfUltralightCRecoveryContext* ctx = malloc(sizeof(MfUltralightCRecoveryContext));
    instance->mf_ultralight_c_recovery_context = ctx;

    size_t uid_len = 0;
    const uint8_t* uid = nfc_device_get_uid(instance->nfc_device, &uid_len);
    memcpy(ctx->uid, uid, uid_len);
    ctx->uid_len = uid_len;

    bool start_poller = true;
    switch(mf_ultralight_c_recovery_load(&ctx->data, ctx->uid, ctx->uid_len)) {
    case MfUltralightCRecoveryLoadResumable:
        ctx->chip = ctx->data.chip;
        if(mf_ultralight_c_recovery_is_complete(&ctx->data)) {
            ctx->step = MfUltralightCRecoveryStepDone;
            start_poller = false;
        } else {
            // Always through Probe, never straight to Wipe. Probe is read-only, and it is what
            // checks the UID, re-reads the config for the lock and AUTH0 refusals, and confirms
            // the fingerprint still matches the file - the only way to tell this card from a
            // genuine one wearing the same UID. Probe then decides whether to resume or, for a
            // file saved before the first page was written, sample the generator like a fresh
            // run: with wiped_pages == 0 the key is still intact and has to be earned.
            ctx->step = MfUltralightCRecoveryStepProbe;
        }
        break;
    case MfUltralightCRecoveryLoadDamaged:
        nfc_scene_mf_ultralight_key_recovery_fail(
            ctx,
            "Challenge file for this\ncard is unreadable.\nErase extent unknown.\nSee /nfc/.ulc_recovery");
        start_poller = false;
        break;
    case MfUltralightCRecoveryLoadNone:
        ctx->step = MfUltralightCRecoveryStepProbe;
        break;
    }

    nfc_scene_mf_ultralight_key_recovery_update_view(instance);
    view_dispatcher_switch_to_view(instance->view_dispatcher, NfcViewWidget);

    if(start_poller) {
        instance->poller = nfc_poller_alloc(instance->nfc, NfcProtocolMfUltralight);
        nfc_poller_start_ex(
            instance->poller, nfc_scene_mf_ultralight_key_recovery_worker_callback, instance);
        nfc_blink_read_start(instance);
    } else {
        // Terminal before the worker ever ran, so nothing will dispatch the outcome: these two
        // paths would otherwise be the only silent ones in the scene, and one of them means the
        // card may already be unrecoverable.
        notification_message(
            instance->notifications,
            (ctx->step == MfUltralightCRecoveryStepDone) ? &sequence_success : &sequence_error);
    }
}

bool nfc_scene_mf_ultralight_key_recovery_on_event(void* context, SceneManagerEvent event) {
    NfcApp* instance = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == NfcCustomEventWorkerUpdate) {
            nfc_scene_mf_ultralight_key_recovery_update_view(instance);
            consumed = true;
        } else if(
            (event.event == NfcCustomEventPollerSuccess) ||
            (event.event == NfcCustomEventPollerFailure)) {
            notification_message(
                instance->notifications,
                (event.event == NfcCustomEventPollerSuccess) ? &sequence_success :
                                                               &sequence_error);
            // The run is over: stop signalling an active read behind a terminal screen whose
            // failure messages all look like "keep holding the card".
            nfc_blink_stop(instance);
            nfc_scene_mf_ultralight_key_recovery_update_view(instance);
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        // Going back one scene lands on the warning dialog, which would re-offer the erase as
        // the way out of a screen that just refused it. Leave to the card menu instead.
        const uint32_t prev_scenes[] = {NfcSceneReadMenu, NfcSceneSavedMenu};
        consumed = scene_manager_search_and_switch_to_previous_scene_one_of(
            instance->scene_manager, prev_scenes, COUNT_OF(prev_scenes));
    }

    return consumed;
}

void nfc_scene_mf_ultralight_key_recovery_on_exit(void* context) {
    NfcApp* instance = context;
    if(instance->poller) {
        nfc_poller_stop(instance->poller);
        nfc_poller_free(instance->poller);
        instance->poller = NULL;
    }
    nfc_blink_stop(instance);
    widget_reset(instance->widget);

    free(instance->mf_ultralight_c_recovery_context);
    instance->mf_ultralight_c_recovery_context = NULL;
}

