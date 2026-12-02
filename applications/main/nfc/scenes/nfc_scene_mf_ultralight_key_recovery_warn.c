#include "../nfc_app_i.h"

// ---- key_recovery_warn -------------------------------------------------

static void
    nfc_scene_mf_ultralight_key_recovery_warn_dialog_callback(DialogExResult result, void* context) {
    NfcApp* nfc = context;
    view_dispatcher_send_custom_event(nfc->view_dispatcher, result);
}

void nfc_scene_mf_ultralight_key_recovery_warn_on_enter(void* context) {
    NfcApp* nfc = context;
    DialogEx* dialog_ex = nfc->dialog_ex;

    dialog_ex_set_context(dialog_ex, nfc);
    dialog_ex_set_result_callback(
        dialog_ex, nfc_scene_mf_ultralight_key_recovery_warn_dialog_callback);

    // The cost has to be on this screen, not in the menu label: it is the last point where the
    // card has a key at all. Afterwards the key is on neither the card nor the SD card - the
    // challenges are what remain, and the key has to be computed from them.
    //
    // Laid out like the two warning dialogs above it in this file - unlock_warn and
    // aes_dict_attack_warn - because a destructive confirmation that looks unlike the app's
    // other destructive confirmations reads as a different kind of screen. Same icon, same
    // corner, same left-aligned text beside it. That costs a line of the message: the icon
    // starts at x=83, so the text has about fourteen characters to a line.
    dialog_ex_set_header(dialog_ex, "Erases the key!", 64, 4, AlignCenter, AlignTop);
    dialog_ex_set_text(dialog_ex, "Only an offline\ntool can restore it.", 4, 18, AlignLeft, AlignTop);
    dialog_ex_set_icon(dialog_ex, 83, 22, &I_WarningDolphinFlip_45x42);
    dialog_ex_set_left_button_text(dialog_ex, "Cancel");
    dialog_ex_set_right_button_text(dialog_ex, "Continue");

    view_dispatcher_switch_to_view(nfc->view_dispatcher, NfcViewDialogEx);
}

bool nfc_scene_mf_ultralight_key_recovery_warn_on_event(void* context, SceneManagerEvent event) {
    NfcApp* nfc = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        if(event.event == DialogExResultRight) {
            scene_manager_next_scene(nfc->scene_manager, NfcSceneMfUltralightKeyRecovery);
            consumed = true;
        } else if(event.event == DialogExResultLeft) {
            consumed = scene_manager_previous_scene(nfc->scene_manager);
        }
    }

    return consumed;
}

void nfc_scene_mf_ultralight_key_recovery_warn_on_exit(void* context) {
    NfcApp* nfc = context;
    dialog_ex_reset(nfc->dialog_ex);
}

