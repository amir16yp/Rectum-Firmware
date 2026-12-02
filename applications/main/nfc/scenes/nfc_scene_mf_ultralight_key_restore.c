#include "../nfc_app_i.h"

#include <dolphin/dolphin.h>
#include "../helpers/mf_ultralight_key_recovery.h"
#include <nfc/helpers/iso14443_crc.h>
#include <nfc/protocols/mf_ultralight/mf_ultralight_poller.h>

// ---- key_restore -------------------------------------------------------
// Writes a recovered key back onto the card and proves it by authenticating. Every step runs on
// an activation of its own - the worker returns NfcCommandReset between them - because these
// clones NAK a WRITE once a READ has happened in the same session. Pages count only once the
// card acknowledges them, so a transient failure resumes at the page that failed.

#define KEY_RESTORE_MAX_RETRIES (10)

typedef enum {
    MfUltralightCRestoreStepCheck,
    MfUltralightCRestoreStepWrite,
    MfUltralightCRestoreStepVerify,
    MfUltralightCRestoreStepDone,
    MfUltralightCRestoreStepFailed,
} MfUltralightCRestoreStep;

/**
 * @brief Said by every refusal that leaves a recovered key on the SD card.
 *
 * Which is all of them but one: there is nothing to keep when no restore file was found.
 */
#define KEY_RESTORE_TAIL_KEPT "\nKey kept - retry."

struct MfUltralightCRestoreContext {
    MfUltralightCRestoreStep step;
    uint8_t uid[ISO14443_3A_MAX_UID_SIZE];
    size_t uid_len;
    uint8_t key[MF_ULTRALIGHT_C_AUTH_DES_KEY_SIZE];
    /**
     * @brief Which silicon the challenge file says this card is, Unknown if it had none.
     *
     * The restore writes a key without a warning screen, so it has to be sure the card on the
     * antenna is the counterfeit and not the genuine one it was cloned from - and those two
     * share a UID by construction. Only the fingerprint can tell them apart.
     */
    MfUltralightCRecoveryChip chip;
    uint8_t pages_written; /**< Key pages already on the card, 0..4. */
    uint8_t retries; /**< Transient failures of the current step. Reset per step. */
    const char* failure; /**< Set with the step; NULL until something refuses. */
    /**
     * @brief What became of the key off-card, decided once the card has proved it.
     *
     * On the screen rather than in a log line: it is the difference between the key surviving
     * this card and living only on it.
     */
    const char* dictionary_outcome;
};

static void
    nfc_scene_mf_ultralight_key_restore_fail(MfUltralightCRestoreContext* ctx, const char* reason) {
    // Not furi_assert: release builds drop it, and that is exactly where a NULL would reach
    // nfc_text_store_set("%s", NULL).
    furi_check(reason);

    ctx->failure = reason;
    // The reason is the whole point of the failure screen, so publish it before the step that
    // sends the UI looking for it.
    __COMPILER_BARRIER();
    ctx->step = MfUltralightCRestoreStepFailed;
}

/** Move to the next step, clearing the budget that belonged to the one being left. */
static void nfc_scene_mf_ultralight_key_restore_advance(
    MfUltralightCRestoreContext* ctx,
    MfUltralightCRestoreStep step) {
    ctx->retries = 0;
    ctx->step = step;
}

/** Charge a transient failure against the current step's budget, failing once it is spent. */
static void nfc_scene_mf_ultralight_key_restore_retry(
    MfUltralightCRestoreContext* ctx,
    const char* give_up_reason) {
    if(++ctx->retries >= KEY_RESTORE_MAX_RETRIES) {
        nfc_scene_mf_ultralight_key_restore_fail(ctx, give_up_reason);
    }
}

/** Translate a configuration refusal into restore wording: nothing here is about erasing. */
static const char* nfc_scene_mf_ultralight_key_restore_gate_message(MfUltralightCRecoveryGate gate) {
    switch(gate) {
    case MfUltralightCRecoveryGateOk:
        return NULL;
    case MfUltralightCRecoveryGateKeyLocked:
        return "Key pages are locked.\nThe key cannot be\nwritten back." KEY_RESTORE_TAIL_KEPT;
    case MfUltralightCRecoveryGateAuth0Protected:
        return "Key pages are read-\nprotected. Unlock the\ncard first." KEY_RESTORE_TAIL_KEPT;
    case MfUltralightCRecoveryGateReadFailed:
    case MfUltralightCRecoveryGateUnknown:
    case MfUltralightCRecoveryGatePrngGenuine:
    case MfUltralightCRecoveryGatePrngInconclusive:
        // The generator verdicts cannot arrive here: gate_config() never returns them, and
        // writing a key back has nothing to do with how the card draws nonces. Listed anyway,
        // with no default arm, so a refusal added to the enum breaks the build rather than
        // silently picking up the generic message below.
        break;
    }

    return "Card configuration could\nnot be read." KEY_RESTORE_TAIL_KEPT;
}

/**
 * @brief Identify the card and check it will take the write, read-only.
 *
 * Its own activation, and no write happens on it. These clones answer a WRITE with a NAK when a
 * READ came first in the same session - which is why
 * nfc_scene_mf_ultralight_key_recovery_do_wipe() writes on activations of their own too - so mixing
 * the two is what reports a perfectly writable card as refusing the write.
 */
static void nfc_scene_mf_ultralight_key_restore_do_check(
    MfUltralightCRestoreContext* ctx,
    MfUltralightPoller* poller) {
    // Pages 0-1 carry the UID, so this identifies the card before anything is written. A
    // counterfeit exists to wear another card's UID, so the dump this scene was entered from is
    // no evidence about the card actually on the antenna.
    MfUltralightPageReadCommandData uid_read = {};
    MfUltralightError error = mf_ultralight_poller_read_page(poller, 0, &uid_read);

    if(error == MfUltralightErrorNone) {
        if(!nfc_scene_mf_ultralight_key_recovery_uid_matches(ctx->uid, ctx->uid_len, &uid_read)) {
            nfc_scene_mf_ultralight_key_restore_fail(
                ctx, "Different card than the\nrecovered key." KEY_RESTORE_TAIL_KEPT);
            return;
        }

        MfUltralightPageReadCommandData config_read = {};
        error =
            mf_ultralight_poller_read_page(poller, MF_ULTRALIGHT_C_CFG_FIRST_PAGE, &config_read);
        if(error == MfUltralightErrorNone) {
            const MfUltralightCRecoveryGate gate = mf_ultralight_c_recovery_gate_config(
                (const uint8_t*)config_read.page, sizeof(config_read.page));
            if(!mf_ultralight_c_recovery_gate_is_ok(gate)) {
                nfc_scene_mf_ultralight_key_restore_fail(
                    ctx, nfc_scene_mf_ultralight_key_restore_gate_message(gate));
                return;
            }

            // A UID match cannot tell the counterfeit from the genuine card it was copied
            // from: carrying that UID is the counterfeit's entire purpose, and a factory
            // MF0ICU2 has AUTH0 = 0x30 with writable key pages, so it would sail through the
            // gate above and lose its key. The fingerprint is the only thing that separates
            // them, which is why the erase refuses on it too.
            const MfUltralightCRecoveryChip probed =
                nfc_scene_mf_ultralight_key_recovery_fingerprint(poller);

            if(probed == MfUltralightCRecoveryChipUnknown) {
                nfc_scene_mf_ultralight_key_restore_fail(
                    ctx,
                    "Not a counterfeit card.\nA genuine card's key\nwould be destroyed." KEY_RESTORE_TAIL_KEPT);
                return;
            }
            if((ctx->chip != MfUltralightCRecoveryChipUnknown) && (probed != ctx->chip)) {
                nfc_scene_mf_ultralight_key_restore_fail(
                    ctx, "Different chip than the\nerased card." KEY_RESTORE_TAIL_KEPT);
                return;
            }

            nfc_scene_mf_ultralight_key_restore_advance(ctx, MfUltralightCRestoreStepWrite);
            return;
        }
    }

    if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
        nfc_scene_mf_ultralight_key_restore_retry(ctx, "Lost the card." KEY_RESTORE_TAIL_KEPT);
    } else {
        nfc_scene_mf_ultralight_key_restore_fail(
            ctx, "Card stopped answering.\nKey not written." KEY_RESTORE_TAIL_KEPT);
    }
}

/** One key page per activation; see do_check() for why nothing else shares the session. */
static void nfc_scene_mf_ultralight_key_restore_do_write(
    MfUltralightCRestoreContext* ctx,
    MfUltralightPoller* poller) {
    // Bounds the card_order index below; the step machine is what keeps it true.
    furi_check(ctx->pages_written < MF_ULTRALIGHT_C_RESTORE_KEY_PAGES);

    const uint8_t page = MF_ULTRALIGHT_C_KEY_PAGE_FIRST + ctx->pages_written;

    // ctx->key is the key that authenticates; the pages hold it in a different order.
    uint8_t card_order[MF_ULTRALIGHT_C_AUTH_DES_KEY_SIZE];
    mf_ultralight_3des_key_swap_order(ctx->key, card_order);

    MfUltralightPage key_page = {};
    // Recomputed per page rather than cached: 16 bytes of context would outlive the four
    // activations it serves, each of which is a full power-cycle and anticollision.
    memcpy(
        key_page.data,
        card_order + ctx->pages_written * MF_ULTRALIGHT_PAGE_SIZE,
        MF_ULTRALIGHT_PAGE_SIZE);

    const MfUltralightError error = mf_ultralight_poller_write_page(poller, page, &key_page);

    if(error == MfUltralightErrorNone) {
        // Counted only once the card acknowledged it, so a retry resumes at the page that
        // failed rather than rewriting bytes that are already there. A landed page ends a step
        // whether or not the next one differs, which is what clears the retry budget.
        ctx->pages_written++;
        nfc_scene_mf_ultralight_key_restore_advance(
            ctx,
            (page == MF_ULTRALIGHT_C_KEY_PAGE_LAST) ? MfUltralightCRestoreStepVerify :
                                                      MfUltralightCRestoreStepWrite);
        return;
    }

    // A card that walked off part way through holds half the recovered key and half of
    // whatever was there before, so it authenticates with neither. Saying "lost the card" alone
    // reads identically to the check step, where nothing was written at all.
    const bool partly_written = (ctx->pages_written != 0);

    if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
        nfc_scene_mf_ultralight_key_restore_retry(
            ctx,
            partly_written ?
                "Lost the card mid-write.\nKey is PART written." KEY_RESTORE_TAIL_KEPT :
                "Lost the card." KEY_RESTORE_TAIL_KEPT);
        return;
    }

    FURI_LOG_E(
        TAG,
        "Page %02X refused a write (error %d), %u pages written",
        page,
        error,
        ctx->pages_written);
    nfc_scene_mf_ultralight_key_restore_fail(
        ctx,
        partly_written ?
            "The card refused the\nwrite. Key is PART\nwritten." KEY_RESTORE_TAIL_KEPT :
            "The card refused the\nwrite." KEY_RESTORE_TAIL_KEPT);
}

/**
 * @brief Authenticate with the key just written.
 *
 * The card itself is the only acceptable proof: a cracked key that does not authenticate must
 * not be allowed to delete the challenges it came from. Its own activation, like every other
 * step; see do_check().
 */
static void nfc_scene_mf_ultralight_key_restore_do_verify(
    MfUltralightCRestoreContext* ctx,
    MfUltralightPoller* poller) {
    MfUltralightC3DesAuthKey key = {};
    memcpy(key.data, ctx->key, sizeof(key.data));

    const MfUltralightError error = mf_ultralight_poller_c_authenticate(poller, &key);

    if(error == MfUltralightErrorNone) {
        nfc_scene_mf_ultralight_key_restore_advance(ctx, MfUltralightCRestoreStepDone);
    } else if(error == MfUltralightErrorAuth) {
        // The card finished the handshake and rejected the key, so the key really is wrong and
        // retrying writes the same bytes again.
        FURI_LOG_E(TAG, "Card rejected the restored key");
        nfc_scene_mf_ultralight_key_restore_fail(
            ctx,
            "The key did not work.\nIt is on the card now,\nbut unproven." KEY_RESTORE_TAIL_KEPT);
    } else if(nfc_scene_mf_ultralight_key_recovery_error_is_transient(error)) {
        nfc_scene_mf_ultralight_key_restore_retry(ctx, "Lost the card." KEY_RESTORE_TAIL_KEPT);
    } else {
        // Refused or garbled the exchange, which says nothing about the key - and these clones
        // are known to NAK a command that follows certain others. Worth the retry budget before
        // blaming a key that may be perfectly correct.
        FURI_LOG_E(TAG, "Verification exchange failed, error %d", error);
        nfc_scene_mf_ultralight_key_restore_retry(
            ctx,
            "Card would not finish\nthe check. Key written,\nunproven." KEY_RESTORE_TAIL_KEPT);
    }
}

static NfcCommand
    nfc_scene_mf_ultralight_key_restore_worker_callback(NfcGenericEventEx event, void* context) {
    furi_assert(event.poller);
    furi_assert(event.parent_event_data);
    furi_assert(context);

    NfcApp* instance = context;
    MfUltralightCRestoreContext* ctx = instance->mf_ultralight_c_restore_context;
    furi_assert(ctx);
    const Iso14443_3aPollerEvent* iso14443_3a_event = event.parent_event_data;

    // Anything but Ready means the card is not usable this cycle; power-cycling and waiting is
    // the right answer, since the user is holding a card against an antenna by hand.
    if(iso14443_3a_event->type != Iso14443_3aPollerEventTypeReady) return NfcCommandReset;

    // A switch, so adding a step breaks the build here as well as in update_view().
    switch(ctx->step) {
    case MfUltralightCRestoreStepCheck:
        nfc_scene_mf_ultralight_key_restore_do_check(ctx, event.poller);
        break;
    case MfUltralightCRestoreStepWrite:
        nfc_scene_mf_ultralight_key_restore_do_write(ctx, event.poller);
        break;
    case MfUltralightCRestoreStepVerify:
        nfc_scene_mf_ultralight_key_restore_do_verify(ctx, event.poller);
        break;
    case MfUltralightCRestoreStepDone:
    case MfUltralightCRestoreStepFailed:
        break;
    }

    if(ctx->step == MfUltralightCRestoreStepDone) {
        view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventPollerSuccess);
        return NfcCommandStop;
    }
    if(ctx->step == MfUltralightCRestoreStepFailed) {
        view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventPollerFailure);
        return NfcCommandStop;
    }

    view_dispatcher_send_custom_event(instance->view_dispatcher, NfcCustomEventWorkerUpdate);
    return NfcCommandReset;
}

static void nfc_scene_mf_ultralight_key_restore_update_view(NfcApp* instance) {
    MfUltralightCRestoreContext* ctx = instance->mf_ultralight_c_restore_context;

    switch(ctx->step) {
    case MfUltralightCRestoreStepCheck:
        nfc_text_store_set(instance, "\e#Checking the card\e#");
        break;
    case MfUltralightCRestoreStepWrite:
        nfc_text_store_set(
            instance,
            "\e#Writing the key back\e#\nPage %u of %u\n%s",
            ctx->pages_written + 1U,
            MF_ULTRALIGHT_C_RESTORE_KEY_PAGES,
            ctx->retries ? "Retrying..." : "Keep the card still");
        break;
    case MfUltralightCRestoreStepVerify:
        nfc_text_store_set(
            instance,
            "\e#Checking the card took the key\e#\n%s",
            ctx->retries ? "Retrying..." : "Keep the card still");
        break;
    case MfUltralightCRestoreStepDone:
        nfc_text_store_set(
            instance, "\e#Key restored and verified\e#\n%s", ctx->dictionary_outcome);
        break;
    case MfUltralightCRestoreStepFailed:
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

/**
 * @brief Put the proven key somewhere that outlives this card, then drop the challenge file.
 *
 * In that order: the challenge file is the only other copy, so it goes last and only once the
 * key is confirmed to be somewhere else. A dictionary that would not take it keeps both files,
 * so the key still exists off the card.
 */
static void nfc_scene_mf_ultralight_key_restore_commit(NfcApp* instance) {
    MfUltralightCRestoreContext* ctx = instance->mf_ultralight_c_restore_context;

    KeysDict* dict = keys_dict_alloc(
        NFC_APP_MF_ULTRALIGHT_C_DICT_USER_PATH,
        KeysDictModeOpenAlways,
        sizeof(MfUltralightC3DesAuthKey));

    MfUltralightC3DesAuthKey key = {};
    memcpy(key.data, ctx->key, sizeof(key.data));
    const bool known = keys_dict_is_key_present(dict, key.data, sizeof(key.data));
    const bool added = !known && keys_dict_add_key(dict, key.data, sizeof(key.data));
    keys_dict_free(dict);

    if(!added && !known) {
        FURI_LOG_E(TAG, "Dictionary would not take the key");
        ctx->dictionary_outcome = "Dictionary write failed:\nkey kept in .ulc_restore";
        return;
    }

    ctx->dictionary_outcome = added ? "Added to the UL-C dictionary." :
                                      "Already in the UL-C dictionary.";

    if(!mf_ultralight_c_restore_delete(ctx->uid, ctx->uid_len)) {
        // The key is safe, so this is not a failure - but the menu will keep offering a restore
        // that has already happened, and that needs explaining on the screen rather than in a
        // log nobody reads.
        ctx->dictionary_outcome = "In the dictionary.\nCould not clear\n.ulc_restore.";
    }

    // Only now, with the key confirmed elsewhere: these are the challenges that made it
    // recoverable. Checked, like the restore file above it - a failure leaves key material on
    // the card after the user has been told both files were cleared, and leaves this card in
    // the app's list inviting a re-crack of a card that is already done.
    if(!mf_ultralight_c_recovery_delete(ctx->uid, ctx->uid_len)) {
        ctx->dictionary_outcome = "In the dictionary.\nCould not clear\n.ulc_recovery.";
    }
}

void nfc_scene_mf_ultralight_key_restore_on_enter(void* context) {
    NfcApp* instance = context;
    // The firmware allocator zeroes; see the note on pvPortMalloc in furi/core/memmgr.c.
    MfUltralightCRestoreContext* ctx = malloc(sizeof(MfUltralightCRestoreContext));
    instance->mf_ultralight_c_restore_context = ctx;

    size_t uid_len = 0;
    const uint8_t* uid = nfc_device_get_uid(instance->nfc_device, &uid_len);
    memcpy(ctx->uid, uid, uid_len);
    ctx->uid_len = uid_len;

    // Filled on the UI thread by commit(), long after the worker sets Done, so it cannot be
    // ordered behind the step the way `failure` is. A redraw queued before Done is drained
    // after it, and would otherwise format "%s" against NULL.
    ctx->dictionary_outcome = "Saving the key...";

    bool start_poller = true;
    switch(mf_ultralight_c_restore_load(ctx->key, ctx->uid, ctx->uid_len)) {
    case MfUltralightCRestoreLoadOk:
        ctx->step = MfUltralightCRestoreStepCheck;
        break;
    case MfUltralightCRestoreLoadDamaged:
        nfc_scene_mf_ultralight_key_restore_fail(
            ctx,
            "Cannot read the restore\nfile. See /nfc/"
            ".ulc_restore" KEY_RESTORE_TAIL_KEPT);
        start_poller = false;
        break;
    case MfUltralightCRestoreLoadNone:
        // Reachable: the menu offers this only when the file exists, but it can go away between
        // the menu being built and the scene being entered. No tail - there is nothing kept.
        nfc_scene_mf_ultralight_key_restore_fail(
            ctx, "No recovered key for\nthis card. Crack its\nchallenges offline.");
        start_poller = false;
        break;
    }

    nfc_scene_mf_ultralight_key_restore_update_view(instance);
    view_dispatcher_switch_to_view(instance->view_dispatcher, NfcViewWidget);

    if(start_poller) {
        // After the first frame and only on the path that uses it: best effort read of the chip
        // the erase recorded for this card, for do_check() to hold the card in the field to.
        // Absent or unreadable only costs the stricter of its two checks.
        MfUltralightCRecoveryData challenges = {};
        if(mf_ultralight_c_recovery_load(&challenges, ctx->uid, ctx->uid_len) ==
           MfUltralightCRecoveryLoadResumable) {
            ctx->chip = challenges.chip;
        }

        instance->poller = nfc_poller_alloc(instance->nfc, NfcProtocolMfUltralight);
        nfc_poller_start_ex(
            instance->poller, nfc_scene_mf_ultralight_key_restore_worker_callback, instance);
        nfc_blink_read_start(instance);
    } else {
        // Terminal before the worker ever ran, so nothing else will announce the outcome.
        notification_message(instance->notifications, &sequence_error);
    }
}

bool nfc_scene_mf_ultralight_key_restore_on_event(void* context, SceneManagerEvent event) {
    NfcApp* instance = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == NfcCustomEventWorkerUpdate) {
            nfc_scene_mf_ultralight_key_restore_update_view(instance);
            consumed = true;
        } else if(
            (event.event == NfcCustomEventPollerSuccess) ||
            (event.event == NfcCustomEventPollerFailure)) {
            // Storage work belongs here rather than in the worker: importing a key reads both
            // dictionary files end to end, and the poller thread must not be held for that.
            if(event.event == NfcCustomEventPollerSuccess) {
                nfc_scene_mf_ultralight_key_restore_commit(instance);
            }
            notification_message(
                instance->notifications,
                (event.event == NfcCustomEventPollerSuccess) ? &sequence_success :
                                                               &sequence_error);
            nfc_blink_stop(instance);
            nfc_scene_mf_ultralight_key_restore_update_view(instance);
            consumed = true;
        }
    } else if(event.type == SceneManagerEventTypeBack) {
        const uint32_t prev_scenes[] = {NfcSceneReadMenu, NfcSceneSavedMenu};
        consumed = scene_manager_search_and_switch_to_previous_scene_one_of(
            instance->scene_manager, prev_scenes, COUNT_OF(prev_scenes));
    }

    return consumed;
}

void nfc_scene_mf_ultralight_key_restore_on_exit(void* context) {
    NfcApp* instance = context;
    if(instance->poller) {
        nfc_poller_stop(instance->poller);
        nfc_poller_free(instance->poller);
        instance->poller = NULL;
    }
    nfc_blink_stop(instance);
    widget_reset(instance->widget);

    free(instance->mf_ultralight_c_restore_context);
    instance->mf_ultralight_c_restore_context = NULL;
}

