// The mods' wheels (formats/db/mod_wheels.h) at Gran Turismo mode's wheel shop, as GT3 Revisited's shop has them: a wheel is
// sold by its brand, one of the shop's makers or a maker of its own.
//
// The shop (GTmodeProject's WheelShopRoot) lists the labels of the script module WheelData: `<maker>_carlist` (and
// `<maker>_carnum`, how many) for each maker of its makers' page, WheelMakerRoot, whose Pane holds a 178 x 58 button per maker
// named by its key (bridgestone, bbs, dunlop / enkei, falken, oz / rays, speedline, yokohama, three to a row 66 apart), the
// key the shop opens with (WheelShopRoot::current_wheel_maker = the button's name), its logo
// image/gtmode/gtauto/logo/<key>.png, and under them the bar `used` (car makers' wheels, `used<NN>_carlist`). A wheel joins
// the end of its brand's list (the brand's key, gt3r::wheel_brand_key, or its first word's: "OZ Racing" is oz). Any other
// brand is a maker of its own: its list, and a button after the disc's (the mod's [brand] logo, else its name in the menu
// font), the `used` bar after them; the Pane is made a scroll window (ScrollWindow > clip > space, as the pages' own) that
// follows the focus, so any number of makers fit. The shop names a maker's wheel by the text "WheelName" of its label: a car's
// stock wheels (game/data/wheel_export.h: "<rim>_stock", the rim the car model's own) by the car's name, else the label in
// capitals.
//
// (GT Auto shows all of it on one page of ours, auto_shop.h, which reads the makers and their lists from here.)

#include "gt4r/formats/db/mod_wheels.h"
#include "gt4r/menu/game_internal.h"
#include "gt4r/menu/runtime.h"

#include "vfs/mod_wheels.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

namespace gt4r::menu {

using script::Kind;
using script::Module;
using script::Value;

namespace {

constexpr float kButtonW = 178, kButtonH = 58, kColumn = 191, kRow = 66;

void add_label(const std::shared_ptr<Module>& lists, const std::string& list, const std::string& label) {
    const std::shared_ptr<script::Variable> v = lists->find(list + "_carlist");
    std::vector<Value>* items = v ? v->value.items() : nullptr;
    if (!items) return;
    if (std::any_of(items->begin(), items->end(), [&](const Value& x) { return x.kind == Kind::String && x.as_string() == label; })) return;
    items->push_back(Value::string(label));
    if (const std::shared_ptr<script::Variable> count = lists->find(list + "_carnum"); count && count->value.kind == Kind::Int)
        count->value = Value::integer(s32(items->size()));
}

struct NewMaker {
    std::string key, name;
    bool logo = false;
};

// A child's text at a place of its parent's (the page's packed numbers no longer its own: a parent of another size scales them).
void place(LiveWidget& w, float x, float y, float width, float height, float parent_w, float parent_h) {
    w.set_property("x", Value::number(x)), w.set_property("y", Value::number(y));
    w.set_property("w", Value::number(width)), w.set_property("h", Value::number(height));
    w.set_property("pack_pw", Value::number(parent_w)), w.set_property("pack_ph", Value::number(parent_h));
}
void set_words(LiveWidget& w, const std::string& text) {
    w.data.properties.erase(std::remove_if(w.data.properties.begin(), w.data.properties.end(),
                                           [](const Property& p) { return p.name == "key" || p.name == "key_page"; }),
                            w.data.properties.end());
    w.set_property("text", Value::string(text));
}

// The makers' page with a button for each new maker, its Pane a scroll window (once).
void add_makers_to_page(Runtime& rt, const std::vector<NewMaker>& makers) {
    const std::shared_ptr<LiveWidget> page = rt.vm().lookup("GTmodeProject::WheelMakerRoot").as<LiveWidget>();
    const std::shared_ptr<LiveWidget> pane = page ? page->child("Pane") : nullptr;
    if (!pane || !pane->is("Composite")) return; // (made a scroll window already, or not the disc's page)
    const std::shared_ptr<LiveWidget> model = pane->child("yokohama"), used = pane->child("used");
    if (!model || !used) return;
    // (Spec II's page has a second bar over `used`: `maker`, the car makers' wheels.)
    const std::shared_ptr<LiveWidget> maker_bar = pane->child("maker");
    int at = 0;
    for (const auto& c : pane->children)
        if (c->is_composite() && c != used && c != maker_bar) ++at;
    const int disc_rows = (at + 2) / 3;
    for (const NewMaker& m : makers) {
        if (pane->child(m.key)) continue;
        std::shared_ptr<LiveWidget> b = model->copy();
        b->rename(m.key);
        b->set_property("x", Value::number(float(at % 3) * kColumn)), b->set_property("y", Value::number(float(at / 3) * kRow));
        b->set_property("w", Value::number(kButtonW)), b->set_property("h", Value::number(kButtonH));
        if (const std::shared_ptr<LiveWidget> bg = b->child("bg")) {
            bg->set_property("image_path", Value::string("image/gtmode/gtauto/logo/" + m.key + ".png"));
            if (!m.logo) bg->set_property("visible", Value::integer(0));
        }
        if (!m.logo)
            if (const std::shared_ptr<LiveWidget> label = used->child("label")) { // the name in the menu font
                std::shared_ptr<LiveWidget> name = label->copy();
                set_words(*name, m.name);
                place(*name, 12, 17, kButtonW - 24, 24, kButtonW, kButtonH);
                b->append(name);
            }
        pane->append(b, maker_bar ? maker_bar.get() : used.get());
        ++at;
    }
    // The bars under the makers go down by the rows added.
    const int rows = (at + 2) / 3;
    if (!maker_bar) used->set_property("y", Value::number(float(rows) * kRow));
    else
        for (const auto& b : {maker_bar, used})
            if (const std::optional<Rect> r = b->data.rect("geometry")) b->set_property("y", Value::number(r->y + float(rows - disc_rows) * kRow));
    const std::optional<Rect> view = pane->data.rect("geometry");
    const std::optional<Rect> bar = used->data.rect("geometry");
    if (!view || !bar) return;
    float bottom = 0;
    for (const auto& c : pane->children)
        if (const std::optional<Rect> r = c->data.rect("geometry")) bottom = std::max(bottom, r->y + r->h);
    // The scroll window in the Pane's place: its clip the Pane's size, the buttons in its space.
    std::shared_ptr<LiveWidget> window = pane->copy();
    window->remove_children();
    window->data.type = "ScrollWindow";
    std::shared_ptr<LiveWidget> clip = window->copy();
    clip->data.type = "Composite";
    clip->rename("clip");
    clip->set_property("x", Value::number(0)), clip->set_property("y", Value::number(0));
    clip->set_property("clip", Value::integer(1));
    const LiveWidget* after = nullptr;
    for (size_t i = 0; i + 1 < page->children.size(); ++i)
        if (page->children[i] == pane) after = page->children[i + 1].get();
    page->remove(pane);
    pane->rename("space");
    pane->set_property("x", Value::number(0)), pane->set_property("y", Value::number(0));
    pane->set_property("h", Value::number(std::max(view->h, bottom + 2)));
    clip->append(pane);
    window->append(clip);
    // The page's scripts name the buttons as the Pane's own (Pane::maker, whose name and list onInitialize sets).
    for (const auto& c : pane->children)
        if (!c->name.empty()) window->define(c->name, Value::of(Kind::Module, c));
    page->append(window, after);
}

} // namespace

void add_mod_wheels_to_lists(GameNatives& n, const std::shared_ptr<Module>& into) {
    Database& d = n.db();
    if (!into || !d.db) return;
    // (GTmodeProject's module, once Gran Turismo mode's script made it)
    const std::shared_ptr<Module> lists = n.rt.vm().lookup("GTmodeProject::WheelData").as<Module>();
    if (!lists) return;
    const db::ModWheels& wheels = d.db->mod_wheels();
    std::map<std::string, std::string> car_of_model; // a disc car model's name, by the model (its stock rim's name)
    for (const db::CarEntry& c : d.cars)
        if (!c.model.empty() && !c.name.empty()) car_of_model.emplace(c.model, c.name);
    std::map<std::string, NewMaker> makers; // the new ones, by key
    for (const db::ModWheel& w : wheels.wheels()) {
        if (!w.for_sale) continue;
        std::string name = w.label;
        for (char& c : name) c = char(std::toupper(u8(c)));
        constexpr std::string_view kStock = "_stock";
        if (w.label.size() > kStock.size() && w.label.compare(w.label.size() - kStock.size(), kStock.size(), kStock) == 0 && w.disc_rim + "_stock" == w.label)
            if (const auto car = car_of_model.find(w.disc_rim); car != car_of_model.end()) name = car->second;
        if (d.rt) d.rt->add_text("WheelName", w.label, name);
        std::string maker;
        for (const std::string& key : {gt3r::wheel_brand_key(w.brand), gt3r::wheel_brand_key(w.brand, true)})
            if (maker.empty() && !key.empty() && key != "used" && lists->find(key + "_carlist") && !makers.count(key)) maker = key;
        if (maker.empty()) { // a maker of its own
            maker = gt3r::wheel_brand_key(w.brand);
            if (maker.empty() || maker == "used") continue;
            NewMaker& m = makers[maker];
            if (m.key.empty()) m.key = maker, m.name = w.brand;
            m.logo = m.logo || !w.brand_logo.empty();
            if (!lists->find(maker + "_carlist")) lists->define(maker + "_carlist", Value::array({})), lists->define(maker + "_carnum", Value::integer(0));
        }
        add_label(lists, maker, w.label);
    }
    std::vector<NewMaker> added;
    for (auto& [key, m] : makers) added.push_back(m);
    add_makers_to_page(n.rt, added);
}

} // namespace gt4r::menu
