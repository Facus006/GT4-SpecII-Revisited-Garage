#include "gt4r/app/game_page.h"

#include "gt4r/app/app.h"
#include "gt4r/menu/auto_pages.h"
#include "gt4r/menu/auto_art.h"
#include "gt4r/menu/faces_car.h"

#include "base/log.h"

#include <algorithm>
#include <cmath>

namespace gt4r {

using menu::digits;
using menu::Property;
using menu::property_of;
using script::Value;

namespace {

constexpr float kScale = 0.75f; // the page's 480 lines on the app's 360

std::vector<std::pair<const menu::Runtime*, std::weak_ptr<GamePage>>>& pages() {
    static std::vector<std::pair<const menu::Runtime*, std::weak_ptr<GamePage>>> list;
    return list;
}
void drop(menu::LiveWidget& w, const char* name);
// Two lights on a car's face besides the page's own: from the viewer's side, high, and a softer one across.
void light(menu::LiveWidget& w, std::vector<std::string> main, std::vector<std::string> across) {
    drop(w, "l0_enable"), drop(w, "l1_enable"), drop(w, "l0_pos"), drop(w, "l1_pos");
    auto& p = w.data.properties;
    p.push_back(property_of("l0_enable", "digit", {"1"})), p.push_back(property_of("l1_enable", "digit", {"1"}));
    p.push_back(property_of("l0_pos", "", std::move(main))), p.push_back(property_of("l1_pos", "", std::move(across)));
}
void drop(menu::LiveWidget& w, const char* name) {
    std::erase_if(w.data.properties, [name](const Property& p) { return p.name == name; });
}

} // namespace

std::shared_ptr<GamePage> GamePage::of(App& app, menu::Runtime& menus) {
    auto& list = pages();
    std::erase_if(list, [](const auto& e) { return e.second.expired(); });
    for (const auto& [m, page] : list)
        if (m == &menus) return page.lock();
    auto made = std::make_shared<GamePage>(app, menus);
    list.emplace_back(&menus, made);
    return made;
}

GamePage::GamePage(App& app, menu::Runtime& menus) : app_(app), menus_(menus), es_(menus.language() == "ES"), drawer_(app), cars_(app) {
    files_ = std::make_unique<menu::Project>([&app](const std::string& path) { return app.vfs()->read(path); }, "gtmode", menus.language());
    MenuCars* cars = &cars_;
    drawer_.draw_live = [cars](const LiveWidget& face, menu::Project* project, const std::string& page, const Rect& at, const SDL_FRect& dst, float opacity) {
        if (face.is("CarFace")) cars->draw(face, project, page, at, dst, opacity);
    };
}
GamePage::~GamePage() {
    begin();
}

void GamePage::sound(const char* name) {
    script::Vm& vm = menus_.vm();
    if (const Value play = vm.attribute(vm.lookup("main::sound"), "play"); play.p) vm.call(play, std::vector<Value>{Value::string(name)});
}

const menu::Widget* GamePage::find(const std::string& path) const {
    const size_t cut = path.find('/');
    for (const menu::Widget& page : files_->pages())
        if (page.name() == path.substr(0, cut)) return cut == std::string::npos ? &page : page.child(path.substr(cut + 1));
    return nullptr;
}

void GamePage::begin() {
    for (const auto& l : layers_) l->remove_children();
    layers_.clear(), panel.reset(), places.clear(), pointing_ = false;
}

void GamePage::layer(const std::string& page) {
    panel = std::make_shared<LiveWidget>();
    panel->data.type = "RootWindow";
    panel->rename(page);
    layers_.push_back(panel);
}

std::shared_ptr<LiveWidget> GamePage::piece(const std::string& path) {
    const menu::Widget* w = find(path);
    if (!w) return nullptr;
    const std::shared_ptr<LiveWidget> made = LiveWidget::build(*w, nullptr);
    panel->append(made);
    return made;
}

void GamePage::ground(const std::string& page, const std::string& title, const std::string& car, s64 credits) {
    layer(page);
    for (const char* part : {"/bg", "/gradation_header", "/gradation_footer"}) piece(page + part);
    layer("Template");
    const std::shared_ptr<LiveWidget> head = piece("Template/Common/Header");
    if (!head) return;
    for (const char* gone : {"DateJP", "DateUS", "Memorycard"})
        if (const auto w = head->child(gone)) head->remove(w);
    if (const auto t = head->child("Title")) {
        if (const auto flag = t->child("kokki")) t->remove(flag);
        if (const auto label = t->child("label")) label->set_property("text", Value::string(title));
    }
    if (const auto c = head->child("Car")) head->remove(c);
    if (const auto m = head->child("Money")) head->remove(m);
    const float right = 618;
    float x = right;
    if (credits >= 0) {
        std::string s = std::to_string(credits);
        for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
        text(right - 110, 18, 110, 22, s, 1, menu::kText, 5, "hc_20");
        const float wide = float(s.size()) * 8.6f + 28;
        art("image/gtmode/common/Cr2.png", right - wide - 7, 18, 22, 22, {255, 196, 40, 255});
        x = right - wide - 18;
    }
    text(x - 330, 18, 330, 22, car, 1, menu::kText, 5, "hc_20");
}

void GamePage::help(const std::string& words) {
    layer("Template");
    if (!tip_) {
        const menu::Widget* w = find("Template/Common/ToolTip");
        if (!w) return;
        tip_ = LiveWidget::build(*w, nullptr);
    }
    if (const auto tip = tip_->child("tip"); tip && tip->data.text("value") != words) tip->set_property("value", Value::string(words));
    panel->append(tip_);
}

void GamePage::icon(const std::string& picture, float x, float y, float w, float h, const std::string& words, float label_x, float label_y, float grown) {
    const float k = 1 + 0.16f * grown;
    art(picture, x - w * k / 2, y - h * k / 2, w * k, h * k);
    const std::shared_ptr<LiveWidget> label = piece("GTAutoRoot/Oil/label");
    if (!label) return;
    drop(*label, "key"), drop(*label, "key_page"), drop(*label, "geometry");
    label->data.properties.push_back(property_of("geometry", "rectangle", {digits(label_x - 18), digits(label_y - 10), "36", "20"}));
    label->set_property("text", Value::string(words));
    if (grown > 0.5f) {
        drop(*label, "text_color");
        label->data.properties.push_back(property_of("text_color", "RGBA", digits(menu::Rgba{255, 240, 190, 255})));
    }
}

void GamePage::frame_picture(const std::string& path, float x, float y, float w, float h) {
    put("FrameImageFace", x, y, w, h).data.properties.push_back(property_of("image_path", "string", {path}));
}

void GamePage::window(float x, float y, float w, float h, const std::string& title) {
    layer("SettingPopup");
    fill(0, 0, 640, 480, {0, 0, 0, 120});
    fill(x + 4, y + 10, w, h - 6, {0, 0, 0, 110});
    fill(x, y + 10, w, h - 10, {186, 184, 194, 244}); // (the head's corners are round)
    art("image/arcade/common/drivingop_head.png", x, y, w, 20);
    text(x, y, w, 20, title, 1, {196, 190, 184, 255}, 4, "hm_16");
}

void GamePage::button(float x, float y, float w, const std::string& words, bool chosen) {
    art(chosen ? "image/arcade/common/ok_buttonbase_o.png" : "image/arcade/common/ok_buttonbase.png", x, y, w, 27);
    dark(x + 6, y, w - 12, 26, words, 4);
}

void GamePage::chip(float x, float y, float w, float h, const u32* words) {
    std::shared_ptr<LiveWidget> c = piece("CarPaintRoot/ColItem/chip");
    if (!c) return;
    for (const char* n : {"geometry", "x", "y", "w", "h"}) drop(*c, n);
    c->data.properties.push_back(property_of("geometry", "rectangle", {digits(x), digits(y), digits(w), digits(h)}));
    for (int i = 0; i < 4; ++i) c->set_property("chip_" + std::to_string(i), Value::integer(s32(words[i])));
}

std::string GamePage::words(const std::string& page, const std::string& key) const {
    return files_->translate(page, key);
}

void GamePage::show_car(const std::shared_ptr<LiveWidget>& face, const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel) {
    face->set_property("car_code", Value::string(label));
    face->set_property("action_type", Value::string("normal")); // (as the pages' scripts say: no studio around it)
    face->set_property("car_color", Value::integer(std::max(paint, 0)));
    drop(*face, "wheel");
    if (!wheel.empty()) face->set_property("wheel", Value::string(wheel));
    if (!face->stand) face->stand = std::make_shared<menu::CarStand>();
    std::copy(sheet, sheet + face->stand->sheet.size(), face->stand->sheet.begin());
    // Its motion object, placed and faded in: a car changed on the face would fade in anew each time.
    auto cell = face->extras.count("car_model") ? std::dynamic_pointer_cast<script::Variable>(face->extras["car_model"]) : nullptr;
    std::shared_ptr<menu::CarModelObject> model = cell ? cell->value.as<menu::CarModelObject>() : nullptr;
    if (!model) {
        model = menu::make_car_model_object();
        face->extras["car_model"] = std::make_shared<script::Variable>(menu::object_value(model));
    }
    if (model->m.placed_car != label) {
        const menu::CarFaceSettings s = menu::car_face_settings(face->data);
        model->m.set_car(s.trans, s.rotate);
        model->m.placed_car = label;
        model->m.cur_alpha = model->m.alpha = 1, model->m.alpha_step = 0;
    }
}

void GamePage::car_front(const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel) {
    if (!front_)
        if (const menu::Widget* w = find("GTAutoRoot/CarFace")) {
            front_ = LiveWidget::build(*w, nullptr);
            drop(*front_, "rotate"), front_->data.properties.push_back(property_of("rotate", "", {"0", "158", "0"})); // (three quarters on)
            light(*front_, {"-0.5", "1", "0.8", "0"}, {"0.8", "0.4", "0.6", "0"});
        }
    if (!front_) return;
    show_car(front_, label, paint, sheet, wheel);
    front_->stand->side = false;
    layer("GTAutoRoot");
    panel->append(front_);
}

void GamePage::car_side(const std::string& label, int paint, const unsigned char* sheet, const std::string& wheel, float middle, float ground, float per_meter) {
    if (!side_)
        if (const menu::Widget* w = find("WheelMakerRoot/CarFace")) {
            side_ = LiveWidget::build(*w, nullptr);
            light(*side_, {"-0.9", "0.9", "0.4", "0"}, {"-0.8", "0.3", "-0.7", "0"});
        }
    if (!side_) return;
    show_car(side_, label, paint, sheet, wheel);
    side_->stand->middle = middle, side_->stand->ground = ground, side_->stand->per_meter = per_meter;
    layer("WheelMakerRoot");
    panel->append(side_);
}

GamePage::Mouse GamePage::mouse() {
    Mouse m;
    for (const gt3r::PointerInput::Action& a : app_.pointer()) {
        const float x = (a.x - 80) / kScale, y = a.y / kScale;
        if (a.kind == gt3r::PointerInput::Action::Kind::Wheel) m.wheel += a.wheel;
        if (a.kind != gt3r::PointerInput::Action::Kind::Hover && a.kind != gt3r::PointerInput::Action::Kind::Click) continue;
        for (auto it = drawn_places_.rbegin(); it != drawn_places_.rend(); ++it) {
            if (x < it->x || y < it->y || x >= it->x + it->w || y >= it->y + it->h) continue;
            m.over = it->id;
            if (a.kind == gt3r::PointerInput::Action::Kind::Click) m.clicked = it->id, m.x = x, m.y = y;
            break;
        }
    }
    return m;
}

std::optional<menu::Key> GamePage::key(Mouse& at, int& speed) {
    using menu::Key;
    at = mouse(), speed = 1;
    const MenuInput& m = app_.menu();
    const int v = m.vertical(), h = m.horizontal();
    if (v || h) {
        held_ = frame_ - last_step_ <= 12 ? held_ + 1 : 0, last_step_ = frame_;
        speed = held_ > 24 ? 5 : held_ > 8 ? 2 : 1;
        return v < 0 ? Key::Up : v > 0 ? Key::Down : h < 0 ? Key::Left : Key::Right;
    }
    static constexpr std::pair<gt3r::PadButton, Key> kPad[] = {
        {gt3r::PadButton::Cross, Key::Accept}, {gt3r::PadButton::Circle, Key::Circle}, {gt3r::PadButton::Square, Key::Square}, {gt3r::PadButton::Triangle, Key::Cancel}, {gt3r::PadButton::L1, Key::L1},
        {gt3r::PadButton::R1, Key::R1},        {gt3r::PadButton::L2, Key::L2},         {gt3r::PadButton::R2, Key::R2},         {gt3r::PadButton::Start, Key::Start}};
    for (const auto& [button, key] : kPad)
        if (m.pressed(button)) return key;
    if (at.clicked >= menu::kPlaceKeys && at.clicked < menu::kPlaceKeys + 4) {
        static constexpr Key kKeys[] = {Key::Accept, Key::Circle, Key::Square, Key::Cancel};
        return kKeys[std::exchange(at.clicked, -1) - menu::kPlaceKeys];
    }
    return std::nullopt;
}

void GameAsk::update(GamePage& g) {
    GamePage::Mouse at;
    int speed;
    const auto k = g.key(at, speed);
    const int n = int(answers_.size());
    const auto answer = [&](int i) {
        open_ = false;
        g.sound(i == n - 1 && n > 1 ? "cancel" : "ok");
        if (const std::function<void()> then = std::move(answers_[size_t(i)].then)) then();
    };
    if (at.over >= 900 && at.over < 900 + n) at_ = at.over - 900;
    if (at.clicked >= 900 && at.clicked < 900 + n) return answer(at.clicked - 900);
    if (!k) return;
    if ((*k == menu::Key::Left || *k == menu::Key::Right) && n > 1) {
        const int to = std::clamp(at_ + (*k == menu::Key::Left ? -1 : 1), 0, n - 1);
        if (to != at_) at_ = to, g.sound("cursor");
    } else if (*k == menu::Key::Accept) answer(at_);
    else if (*k == menu::Key::Cancel || *k == menu::Key::Circle) open_ = false, g.sound("cancel");
}

void GameAsk::draw(GamePage& g) {
    constexpr float w = 420, x = (640 - w) / 2;
    const float h = 20 + 24 + 20 * float(lines_.size()) + 46, y = (438 - h) / 2;
    g.window(x, y, w, h, title_);
    for (size_t i = 0; i < lines_.size(); ++i) g.dark(x + 12, y + 32 + 20 * float(i), w - 24, 20, lines_[i], 4);
    const int n = int(answers_.size());
    const float step = 136, left = 320 - step * float(n) / 2;
    for (int i = 0; i < n; ++i) {
        const float bx = left + step * float(i) + 2, by = y + h - 38;
        g.button(bx, by, 132, answers_[size_t(i)].words, i == at_);
        g.place(900 + i, bx, by, 132, 27);
        if (i == at_) g.point(bx, by, 132, 27);
    }
}

void GamePage::dark(float x, float y, float w, float h, const std::string& s, int align) {
    auto& p = put("TextFace", x, y, w, h).data.properties;
    p.push_back(property_of("text", "string", {s})), p.push_back(property_of("font", "string", {"hm_16"}));
    p.push_back(property_of("text_color", "RGBA", digits(kInk))), p.push_back(property_of("align", "digit", {std::to_string(align)}));
    p.push_back(property_of("adjust_scale", "digit", {"1"}));
}

void GamePage::render(gt3r::Ui& ui) {
    const float x = (ui.width() - 640 * kScale) / 2;
    ui.fill(0, 0, ui.width(), Ui::kHeight, {0, 0, 0, 255});
    const u64 now = std::max<u64>(frame_ + 1, SDL_GetTicks() * 60 / 1000);
    const int steps = int(std::min<u64>(now - frame_, 8));
    frame_ = now;
    for (int i = 0; i < steps; ++i) cursor_.glide(pointing_);
    drawer_.menu_frame = frame_;
    cars_.begin_frame(frame_, frame_);
    for (const auto& l : layers_) drawer_.draw(*files_, *l, x, 0, kScale, 0);
    cars_.end_frame();
    if (pointing_) cursor_.draw(menus_, drawer_, x, kScale);
    drawn_places_ = places;
}

void GameMenu::update(GamePage& g) {
    using menu::Key;
    GamePage::Mouse at;
    int speed;
    const auto k = g.key(at, speed);
    const int n = int(lines_.size());
    const auto take = [&](int i) {
        const std::function<void()> then = lines_[size_t(i)].then; // (it may ask again)
        open_ = false, g.sound(then ? "ok" : "cancel");
        if (then) then();
    };
    if (at.over >= 950 && at.over < 950 + n) at_ = at.over - 950;
    if (at.clicked >= 950 && at.clicked < 950 + n) return take(at.clicked - 950);
    if (!k) return;
    switch (*k) {
    case Key::Up:
    case Key::Down: {
        const int to = std::clamp(at_ + (*k == Key::Up ? -1 : 1), 0, n - 1);
        if (to != at_) at_ = to, g.sound("cursor");
        return;
    }
    case Key::Accept: return take(at_);
    case Key::Cancel:
    case Key::Circle: return g.sound("cancel"), void(open_ = false);
    default: return;
    }
}

void GameMenu::draw(GamePage& g) {
    constexpr float w = 250, row = 32;
    const float h = 40 + row * float(lines_.size()), x = (640 - w) / 2, y = 240 - h / 2;
    g.window(x, y, w, h, title_);
    for (size_t i = 0; i < lines_.size(); ++i) {
        const float ry = y + 32 + row * float(i);
        g.button(x + 35, ry, w - 70, lines_[i].words, int(i) == at_);
        g.place(950 + int(i), x + 35, ry, w - 70, 27);
        if (int(i) == at_) g.point(x + 35, ry, w - 70, 27);
    }
}

} // namespace gt4r
