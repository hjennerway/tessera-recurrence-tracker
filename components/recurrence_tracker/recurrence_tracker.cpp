#include "recurrence_tracker.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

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

std::string fill_text(std::string text, const char *marker, const char *value) {
  const auto position = text.find(marker);
  if (position != std::string::npos) text.replace(position, std::strlen(marker), value);
  return text;
}

class CompletePopup : public tessera::Popup {
 public:
  CompletePopup(const RecurrenceTracker *plugin, std::string entity, std::string question)
      : plugin_(plugin), entity_(std::move(entity)), question_(std::move(question)) {}

  void open(const tessera::PopupContext &context) override {
    const int gap = ui::px(8);
    const int body_height = ui::line_height(Font::BODY);
    key_height_ = std::max(ui::mm(8.0f), body_height + 2 * gap);
    const int prompt_width = std::max(1, context.width - context.corner);
    const int prompt_limit = context.height - key_height_ - body_height - 2 * gap;

    lv_point_t measured{};
    lv_text_get_size(&measured, question_.c_str(), ui::font(Font::TITLE), 0, 0, prompt_width, LV_TEXT_FLAG_NONE);
    const int prompt_height = std::max(ui::line_height(Font::TITLE), std::min<int>(measured.y, prompt_limit));
    prompt_ = ui::text(context.parent, Font::TITLE, theme::INK);
    lv_obj_set_size(prompt_, prompt_width, prompt_height);
    ui::set_text(prompt_, question_);

    width_ = context.width;
    key_top_ = std::max(context.key, prompt_height) + gap;
    cancel_width_ = (width_ - gap) / 2;
    confirm_left_ = cancel_width_ + gap;
    cancel_ = make_key(context.parent, 0, cancel_width_, "cancel", theme::KEY, theme::INK);
    confirm_ = make_key(context.parent, confirm_left_, width_ - confirm_left_, "mark_done", theme::ACCENT, theme::ON_ACCENT);

    error_ = ui::label(context.parent, Font::BODY, theme::INK);
    lv_obj_set_pos(error_, 0, key_top_ + key_height_ + gap);
    lv_obj_set_size(error_, width_, 0);
    lv_obj_set_style_text_align(error_, LV_TEXT_ALIGN_CENTER, 0);
  }

  void on_tap() override {
    const auto point = tessera::tap_point();
    if (point.y < key_top_ || point.y >= key_top_ + key_height_) return;
    if (point.x >= 0 && point.x < cancel_width_) {
      tessera::close_popup(plugin_);
      return;
    }
    if (point.x < confirm_left_ || point.x >= width_) return;

    if (tessera::action("recurrence_tracker.mark_complete", entity_)) {
      tessera::close_popup(plugin_);
      return;
    }
    ui::set_text(error_, plugin_->text("send_failed"));
    lv_obj_set_height(error_, ui::line_height(Font::BODY));
  }

  void on_theme() override {
    ui::set_color(prompt_, theme::INK);
    ui::set_fill(cancel_.background, tessera::Tone::NORMAL, theme::KEY);
    ui::set_color(cancel_.label, theme::INK);
    ui::set_fill(confirm_.background, tessera::Tone::NORMAL, theme::ACCENT);
    ui::set_color(confirm_.label, theme::ON_ACCENT);
    ui::set_color(error_, theme::INK);
  }

 private:
  struct Key {
    lv_obj_t *background;
    lv_obj_t *label;
  };

  Key make_key(lv_obj_t *parent, int left, int width, const char *text, theme::Role fill, theme::Role ink) {
    auto *background = ui::block(parent, fill);
    lv_obj_set_pos(background, left, key_top_);
    lv_obj_set_size(background, width, key_height_);
    if constexpr (tessera::PLUGIN_API_MINOR >= 31) ui::takes_taps(background);
    auto *label = ui::label(background, Font::BODY, ink);
    lv_obj_set_width(label, width);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
    ui::set_text(label, plugin_->text(text));
    return {background, label};
  }

  const RecurrenceTracker *plugin_;
  std::string entity_;
  std::string question_;
  Key cancel_{};
  Key confirm_{};
  lv_obj_t *prompt_ = nullptr;
  lv_obj_t *error_ = nullptr;
  int width_ = 0;
  int key_top_ = 0;
  int key_height_ = 0;
  int cancel_width_ = 0;
  int confirm_left_ = 0;
};

class TaskTile : public tessera::Tile {
 public:
  explicit TaskTile(const RecurrenceTracker *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &context) override {
    width_ = context.width;
    height_ = context.height;
    entity_ = context.entity;
    tile_name_ = context.name;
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
    std::string name = tile_name_.c_str();
    if (name.empty()) {
      name = data["name"] | "";
      const char *task_name = attributes["task_name"] | "";
      if ((name.empty() || name == entity_) && *task_name) name = task_name;
      if (name.empty()) name = entity_.empty() ? plugin_->text("task") : entity_;
    }

    const char *state = data["state"] | "";
    const double frequency = attributes["frequency_days"] | 0.0;
    const bool has_frequency = std::isfinite(frequency) && frequency > 0;
    can_complete_ = !entity_.empty() && *state && std::strcmp(state, "unavailable") != 0 && has_frequency;
    name_ = name.c_str();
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
    if (!has_frequency) {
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

  void on_tap() override {
    if (!can_complete_) return;
    auto question = fill_text(plugin_->text("confirm_task"), "{task}", name_.c_str());
    tessera::show_popup(plugin_, [plugin = plugin_, entity = entity_, question = std::move(question)]() {
      return new CompletePopup(plugin, entity, question);
    });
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
    return fill_text(plugin_->text(plural), "{n}", number);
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
  tessera::Text tile_name_;
  tessera::Text name_;
  double warning_ = 40;
  double due_ = 80;
  bool can_complete_ = false;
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
