/*
 * SPDX-License-Identifier: MIT
 *
 * Settings > Theme (see settings_appearance_page.hpp).
 */

#include "settings_appearance_page.hpp"

#include "settings_session_model.hpp"

#include "../launcher_theme.hpp"
#include "../model/theme_mode_model.hpp"

#include "cp0_ui_theme.h"

#include <utility>

LvSettingAppearanceChoicePage3::LvSettingAppearanceChoicePage3(lv_obj_t *parent, const NodeIter &parent_node,
                                                               std::function<void()> back_callback)
    : LvSettingValuePage3Base(parent_node, {})
{
    current_ = launcher_theme::mode(); /* read before initialize(): it selects this row (the rows are the ids) */
    back_callback_ = std::move(back_callback);
    LeaveSelfPage = [this] { request_back(); };
    initialize(parent);
}

LvSettingAppearanceChoicePage3::~LvSettingAppearanceChoicePage3()
{
    LeaveSelfPage = nullptr;
    back_callback_ = nullptr;
}

void LvSettingAppearanceChoicePage3::choice_set_observer(SettingsChoiceObserver *observer)
{
    LvSettingValuePage3Base::choice_set_observer(observer);
    observer_ = observer;
}

int LvSettingAppearanceChoicePage3::initial_selection() const
{
    return current_;
}

SettingApiResult LvSettingAppearanceChoicePage3::activate_selected()
{
    if (!theme_mode::valid(selected_index)) return SettingApiResult::Failure;
    if (selected_index == current_) {
        request_back(); /* nothing to change */
        return SettingApiResult::Success;
    }
    /* the native host asks (a Dialog over the list) and answers through choice_confirm_reply(); the legacy roller
     * Settings has no Theme entry */
    if (!observer_) return SettingApiResult::Failure;
    asked_ = selected_index;
    observer_->choice_confirm("Restart the launcher?", "This restarts the launcher and closes open apps.", "Cancel",
                              "Restart");
    return SettingApiResult::Pending;
}

void LvSettingAppearanceChoicePage3::choice_confirm_reply(bool confirmed)
{
    if (asked_ < 0) return;
    const int row = asked_;
    asked_ = -1;
    if (!confirmed) {
        keep_current();
        return;
    }
    if (!launcher_theme::store(row)) {
        keep_current();
        report_status("Theme could not be saved", true);
        return;
    }
    current_ = row;
    report_status("Restarting the launcher", false);
    /* the orderly end of the main loop, exit status 76: the unit starts the launcher again (main.cpp), which applies
     * the stored theme before it builds a screen */
    launcher_session::request_restart();
}

void LvSettingAppearanceChoicePage3::keep_current()
{
    select(current_); /* the list's check stays on the theme in force */
}

void LvSettingAppearanceChoicePage3::request_back()
{
    if (back_requested_) return;
    back_requested_ = true;
    if (back_callback_) back_callback_();
}

std::unique_ptr<DComponens::LvglComponensBase> settings_appearance_choice_page_factory(
    lv_obj_t *parent, const NodeIter &page_node, std::function<void()> back_callback)
{
    return std::make_unique<LvSettingAppearanceChoicePage3>(parent, page_node, std::move(back_callback));
}

namespace settings_appearance {

void append_options(Tree &tree, const NodeIter &appearance)
{
    for (int id = 0; id < theme_mode::kCount; ++id) {
        const char *name = cp0_ui_theme_name(id); /* "Dark", "Light", "High contrast", "Green terminal" */
        tree.append_child(appearance, SettingEntry{name ? name : "?"});
    }
}

} // namespace settings_appearance
