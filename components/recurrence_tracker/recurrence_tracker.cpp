#include "recurrence_tracker.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace esphome::recurrence_tracker {
namespace {

using tessera::CardColor;
using tessera::Font;
namespace ui = tessera::ui;

CardColor progress_color(double elapsed_percent, double warning, double due) {
  if (elapsed_percent < warning) return CardColor::GREEN;
  if (elapsed_percent <= due) return CardColor::YELLOW;
  return CardColor::RED;
}

class TaskTile : public tessera::Tile {
 public:
  explicit TaskTile(const RecurrenceTracker *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &context) override {
    width_ = context.width;
    height_ = context.height;
    entity_ = context.entity;
    warning_ = std::clamp(context.options["warning_threshold"] | 40.0, 0.0, 100.0);
    due_ = std::clamp(context.options["due_threshold"] | 80.0, warning_, 100.0);

    name_label_ = ui::label(context.parent, Font::TITLE, theme::INK);
    if (context.options["show_days_since"] | true) {
      since_label_ = ui::label(context.parent, Font::HEADLINE, theme::INK);
    }
    if (context.options["show_next_due"] | true) {
      due_label_ = ui::label(context.parent, Font::BODY_LARGE, theme::SLATE);
    }
    for (auto *label : {name_label_, since_label_, due_label_}) {
      if (!label) continue;
      lv_obj_set_width(label, width_);
      lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    }
  }

  void on_state(JsonObjectConst data) override {
    const auto attributes = data["attributes"].as<JsonObjectConst>();
    const char *reported_name = data["name"] | "";
    const char *task_name = attributes["task_name"] | "";
    std::string name = reported_name;
    if ((name.empty() || name == entity_) && *task_name) name = task_name;
    if (name.empty()) name = entity_.empty() ? plugin_->text("task") : entity_;

    const char *state = data["state"] | "";
    const double frequency = attributes["frequency_days"] | 0.0;
    color_ = CardColor::NONE;
    if (!*state) {
      render_notice(name, entity_.empty() ? "choose_task" : "waiting");
      return;
    }
    if (std::strcmp(state, "unavailable") == 0) {
      color_ = progress_color(100.0, warning_, due_);
      render_notice(name, "unavailable");
      return;
    }
    if (!std::isfinite(frequency) || frequency <= 0) {
      render_notice(name, "choose_task");
      return;
    }

    char *end = nullptr;
    const double elapsed = std::strtod(state, &end);
    const bool completed = end != state && !*end && std::isfinite(elapsed);
    const double percent = completed ? (elapsed / frequency) * 100.0 : 100.0;
    color_ = progress_color(percent, warning_, due_);
    if (!completed) {
      render(name, plugin_->text("never"), plugin_->text("not_completed"));
      return;
    }

    const auto since = format_days(elapsed, "one_day_ago", "days_ago");
    const auto next_due = elapsed >= frequency
                              ? std::string(plugin_->text("due"))
                              : format_days(frequency - elapsed, "one_day_left", "days_left");
    render(name, since, next_due);
  }

  void on_theme() override {
    ui::set_card_color(color_);
    ui::set_color(name_label_, theme::INK);
    if (since_label_) ui::set_color(since_label_, theme::INK);
    if (due_label_) ui::set_color(due_label_, theme::SLATE);
  }

 private:
  std::string format_days(double days, const char *singular, const char *plural) const {
    if (days == 1) return plugin_->text(singular);
    char number[32];
    std::snprintf(number, sizeof(number), "%.15g", days);
    std::string phrase = plugin_->text(plural);
    const auto marker = phrase.find("{n}");
    if (marker != std::string::npos) phrase.replace(marker, 3, number);
    return phrase;
  }

  void render_notice(const std::string &name, const char *key) {
    const char *notice = plugin_->text(key);
    render(name, since_label_ ? notice : "", since_label_ ? "" : notice);
  }

  void render(const std::string &name, const std::string &since, const std::string &next_due) {
    ui::set_card_color(color_);
    struct Line {
      lv_obj_t *label;
      const std::string &text;
      Font font;
    };
    Line lines[] = {
        {name_label_, name, Font::TITLE},
        {since_label_, since, Font::HEADLINE},
        {due_label_, next_due, since_label_ ? Font::BODY_LARGE : Font::HEADLINE},
    };

    int gap = ui::px(4);
    int total_height = -gap;
    int count = 0;
    for (auto &line : lines) {
      if (!line.label || line.text.empty()) continue;
      if (ui::text_width(line.text, line.font) > width_) line.font = Font::BODY;
      total_height += ui::line_height(line.font) + gap;
      ++count;
    }
    const bool compact = total_height > height_;
    if (compact) {
      gap = 0;
      total_height = count * ui::line_height(Font::BODY);
    }
    int top = std::max(0, (height_ - total_height) / 2);

    for (const auto &line : lines) {
      if (!line.label) continue;
      if (line.text.empty()) {
        lv_obj_add_flag(line.label, LV_OBJ_FLAG_HIDDEN);
        continue;
      }
      lv_obj_remove_flag(line.label, LV_OBJ_FLAG_HIDDEN);
      const Font font = compact ? Font::BODY : line.font;
      ui::set_font(line.label, font);
      ui::set_text(line.label, line.text);
      lv_obj_set_y(line.label, top);
      top += ui::line_height(font) + gap;
    }
  }

  const RecurrenceTracker *plugin_;
  std::string entity_;
  double warning_ = 40;
  double due_ = 80;
  CardColor color_ = CardColor::NONE;
  int width_ = 0;
  int height_ = 0;
  lv_obj_t *name_label_ = nullptr;
  lv_obj_t *since_label_ = nullptr;
  lv_obj_t *due_label_ = nullptr;
};

}  // namespace

void RecurrenceTracker::setup() {
  add_tile("task", [this]() { return new TaskTile(this); });
}

}  // namespace esphome::recurrence_tracker
