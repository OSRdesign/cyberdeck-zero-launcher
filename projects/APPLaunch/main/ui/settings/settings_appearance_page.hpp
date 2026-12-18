/*
 * SPDX-License-Identifier: MIT
 *
 * Settings > Theme (report 067, launcher themes step 1, task T5; the row was "Appearance" until T9), in the native
 * Settings tree only, the root row right after Screen:
 *
 *   Theme        Dark / Light / High contrast / Green terminal (a value page: a ChoicePage in the native host, the
 *                cp0_ui_theme.h ids in that order). The current value is the theme this launcher started with
 *                (launcher_theme::mode()). Picking another one asks first ("Restart the launcher?": this restarts the
 *                launcher and closes open apps); Restart stores it (config "theme" through the config service,
 *                SetManyAndSave) and ends the launcher with the restart exit status (launcher_session::request_restart(),
 *                76): its unit starts it again and the new launcher applies the theme before it builds a screen
 *                (launcher_theme::apply_at_start()). Cancel (or Esc) keeps the current value.
 *
 * The legacy roller Settings (stock builds without the dpi-scaled backend) does not get it.
 */
#pragma once

#include "lvgl_components.hpp"

#include <functional>
#include <memory>

// Theme: Dark / Light / High contrast / Green terminal.
class LvSettingAppearanceChoicePage3 : public LvSettingValuePage3Base {
public:
    LvSettingAppearanceChoicePage3(lv_obj_t *parent, const NodeIter &parent_node,
                                   std::function<void()> back_callback);
    ~LvSettingAppearanceChoicePage3() override;

    void choice_set_observer(SettingsChoiceObserver *observer) override;
    void choice_confirm_reply(bool confirmed) override;

protected:
    int initial_selection() const override;
    SettingApiResult activate_selected() override;

private:
    void request_back();
    void keep_current();

    int current_ = 0; /* the theme this launcher started with (its row) */
    int asked_ = -1;  /* the row waiting for the confirmation, -1: none */
    bool back_requested_ = false;
    SettingsChoiceObserver *observer_ = nullptr;
    std::function<void()> back_callback_;
};

std::unique_ptr<DComponens::LvglComponensBase> settings_appearance_choice_page_factory(
    lv_obj_t *parent, const NodeIter &page_node, std::function<void()> back_callback);

namespace settings_appearance {

// Appends the themes (the page's rows) to the Theme node. Native Settings only.
void append_options(Tree &tree, const NodeIter &appearance);

} // namespace settings_appearance
