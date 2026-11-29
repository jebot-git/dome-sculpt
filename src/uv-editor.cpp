// SPDX-License-Identifier: GPL-3.0-or-later
#include "uv-editor.hpp"
#include "appearance.h"
#include "ui-conventions.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Menu_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/fl_draw.H>
namespace dome {
namespace {
class UvCanvas : public Fl_Widget {
  Document &doc_;
  bool dragging_ = false, wheeling_ = false;
  float last_u_ = 0, last_v_ = 0;
  int side() const { return std::max(1, std::min(w(), h()) - (h()<140?8:40)); }
  int left() const { return x() + (w() - side()) / 2; }
  int top() const { return y() + (h() - side()) / 2; }
  static void wheel_finished(void *data) {
    auto &self = *static_cast<UvCanvas *>(data);
    self.wheeling_ = false;
    auto view = self.doc_.frame().state->uv;
    if (view && !view->committing && !view->solving && view->topology) {
      try {
        self.doc_.edit_uv(UvAction::EndGesture);
      } catch (const std::exception &e) {
        self.doc_.report_error(e.what());
      }
    }
  }
  void finish_gesture() {
    Fl::remove_timeout(wheel_finished, this);
    dragging_ = wheeling_ = false;
    auto view = doc_.frame().state->uv;
    if (view && !view->committing && !view->solving && view->topology)
      doc_.edit_uv(UvAction::EndGesture);
  }

public:
  UvCanvas(int x, int y, int w, int h, Document &d)
      : Fl_Widget(x, y, w, h), doc_(d) {}
  ~UvCanvas() override { Fl::remove_timeout(wheel_finished, this); }
  int handle(int event) override try {
    auto view = doc_.frame().state->uv;
    if (view && (view->solving || view->committing || !view->topology) &&
        (event == FL_PUSH || event == FL_DRAG || event == FL_MOUSEWHEEL)) return 1;
    if (event == FL_FOCUS)
      return 1;
    if (event == FL_UNFOCUS) {
      finish_gesture();
      return 1;
    }
    if (event == FL_KEYDOWN && (Fl::event_state() & FL_CTRL) &&
        Fl::event_key() == 'z') {
      finish_gesture();
      doc_.edit_uv(Fl::event_state(FL_SHIFT) ? UvAction::Redo : UvAction::Undo);
      redraw();
      return 1;
    }
    if (event == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
      float u = float(Fl::event_x() - left()) / side(),
            v = float(Fl::event_y() - top()) / side();
      if (u < 0 || u > 1 || v < 0 || v > 1)
        return 1;
      take_focus();
      finish_gesture();
      doc_.edit_uv(UvAction::Pick, u, v);
      doc_.edit_uv(UvAction::BeginGesture);
      dragging_ = true;
      last_u_ = u;
      last_v_ = v;
      redraw();
      return 1;
    }
    if (event == FL_DRAG && dragging_) {
      float u = float(Fl::event_x() - left()) / side(),
            v = float(Fl::event_y() - top()) / side();
      doc_.edit_uv(UvAction::BeginGesture);
      doc_.edit_uv(UvAction::Move, u - last_u_, v - last_v_);
      last_u_ = u;
      last_v_ = v;
      redraw();
      return 1;
    }
    if (event == FL_RELEASE) {
      finish_gesture();
      return 1;
    }
    if (event == FL_MOUSEWHEEL) {
      if (!wheeling_)
        finish_gesture();
      doc_.edit_uv(UvAction::BeginGesture);
      wheeling_ = true;
      Fl::remove_timeout(wheel_finished, this);
      Fl::add_timeout(.25, wheel_finished, this);
      doc_.edit_uv(
          Fl::event_state(FL_SHIFT) ? UvAction::Rotate : UvAction::Scale,
          Fl::event_state(FL_SHIFT) ? -.05f * Fl::event_dy()
                                    : std::exp(-.05f * Fl::event_dy()));
      redraw();
      return 1;
    }
    return Fl_Widget::handle(event);
  } catch (const std::exception &e) {
    doc_.report_error(e.what());
    return 1;
  }
  void draw() override {
    auto s = doc_.frame().state;
    if (!s->uv)
      return;
    auto &v = *s->uv;
    auto &m = *v.mesh;
    fl_push_clip(x(), y(), w(), h());
    fl_color(s->light ? fl_rgb_color(208, 208, 208) : fl_rgb_color(48, 48, 48));
    fl_rectf(x(), y(), w(), h());
    if (!v.topology) { fl_pop_clip(); return; }
    auto line = [&](std::array<float, 2> a, std::array<float, 2> b) {
      for (int k = 0; k < 2; ++k) {
        a[k] = std::clamp(a[k], -1.f, 2.f);
        b[k] = std::clamp(b[k], -1.f, 2.f);
      }
      fl_line(left() + int(a[0] * side()), top() + int(a[1] * side()),
              left() + int(b[0] * side()), top() + int(b[1] * side()));
    };
    fl_color(s->light ? fl_rgb_color(170, 170, 170) : fl_rgb_color(70, 70, 70));
    for (int i = 0; i <= 8; ++i) {
      float p = i / 8.f;
      line({p, 0}, {p, 1});
      line({0, p}, {1, p});
    }
    for (auto &e : v.topology->edges) {
      bool selected = false;
      for (auto c : e.corners)
        selected |=
            v.topology->face_island[c / 3] == v.topology->face_island[v.face];
      fl_color(selected ? FL_SELECTION_COLOR : FL_FOREGROUND_COLOR);
      if (std::any_of(e.corners.begin(), e.corners.end(),
                      [&](auto c) { return m.uv_seams[c]; }))
        fl_color(fl_rgb_color(255, 170, 80));
      for (auto c : e.corners)
        line(m.uv[m.indices[c]], m.uv[m.indices[c / 3 * 3 + (c + 1) % 3]]);
    }
    if (v.edge < m.indices.size()) {
      auto a = v.edge, b = a / 3 * 3 + (a + 1) % 3;
      fl_color(FL_SELECTION_COLOR);
      fl_line_style(FL_SOLID, 3);
      line(m.uv[m.indices[a]], m.uv[m.indices[b]]);
      fl_line_style(0);
    }
    if (v.vertices)
      for (uint32_t i = 0; i < m.uv.size(); ++i) {
        auto p = m.uv[i];
        if (p[0] < -1 || p[0] > 2 || p[1] < -1 || p[1] > 2)
          continue;
        fl_color(m.uv_pins[i]    ? fl_rgb_color(255, 170, 80)
                 : i == v.vertex ? FL_SELECTION_COLOR
                                 : FL_FOREGROUND_COLOR);
        int n = i == v.vertex ? 9 : 5;
        fl_rectf(left() + int(p[0] * side()) - n / 2,
                 top() + int(p[1] * side()) - n / 2, n, n);
      }
    fl_pop_clip();
  }
};
} // namespace
void edit_uv(Document &doc) {
  doc.begin_uv();
  try {
    int row = std::max(32, dx::size + 14), sx, sy, sw, sh;
    Fl::screen_work_area(sx, sy, sw, sh);
    // DomeD can report the full output here. Leave room for its menu and taskbar.
    int width = std::min(std::max(840, dx::size * 46), sw - 40),
        height = std::min(900, sh - 4 * row);
    const bool compact_tools=width<dx::size*30+64;
    const bool compact=compact_tools||height<row*8;
    const int toolbar_height=row*(compact_tools?1:4),status_height=compact_tools?std::max(row,dx::size*2+8):row;
    DomeDialog window(width, height, "UV editor");
    window.begin();
    UvCanvas canvas(0, toolbar_height, width, height-toolbar_height-status_height-row, doc);
    Fl_Box status(12, height-row-status_height, width-24, status_height);
    status.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    struct Command {
      Document *doc;
      UvCanvas *canvas;
      Fl_Box *status;
      Fl_Button *apply;
      UvAction action;
      float value;
    };
    std::vector<std::unique_ptr<Command>> commands;
    std::vector<Fl_Button *> buttons;
    Fl_Menu_Button *tools=nullptr;
    std::vector<std::pair<int,size_t>> tool_items;
    auto refresh = [&] {
      auto state = doc.frame().state;
      auto v = state->uv;
      if (!v) {
        window.hide();
        return;
      }
      const char *full_status=
          v->solving ? state->message.c_str()
          : !state->error.empty() ? state->error.c_str()
          : (v->retain_paint_sampling||(v->retain_normal_sampling&&v->paint_sampling_available))
              ? (compact_tools?(v->normal_sampling_available?"Paint and normal detail kept. UVs stay editable.":"Paint detail kept. UVs stay editable."):(v->normal_sampling_available?"UV layout changes; paint and normal detail keep their existing coordinates.":"UV layout changes; paint detail keeps its existing coordinates."))
          : v->retain_normal_sampling
              ? (compact_tools?"Normal detail kept; save the native project.":"Original normal detail keeps its coordinates. Save the native project to retain editable sources.")
          : v->snap_translation && v->valid ? "Drag a chart to move it in paint texel steps."
          : v->valid
              ? (compact_tools?"Drag UVs; wheel scales, Shift+wheel turns.":v->vertices ? "Vertices: drag | Wheel: scale | Shift+wheel: "
                               "turn | Orange: pinned/cut"
                             : "Islands: drag | Wheel: scale | Shift+wheel: "
                               "turn | Pick seam edge for Seam/Stitch")
              : v->error.c_str();
      const char *shown=full_status;
      if(compact&&!v->solving&&state->error.empty()&&v->valid&&!v->snap_translation){
        shown=v->retain_paint_sampling?"Paint and normal detail kept.":v->retain_normal_sampling?"Normal detail kept. Save project.":
          v->vertices?"Vertices: drag; wheel scales":"Islands: drag; wheel scales";
      }
      status.copy_label(shown);
      if(std::string_view(status.tooltip()?status.tooltip():"")!=full_status)status.copy_tooltip(full_status);
      if (buttons.size() > 5) {
        for (auto button : buttons)if(button){
          if (v->committing || v->solving || !v->topology)button->deactivate();else button->activate();}
        if(tools){if(v->committing||v->solving||!v->topology)tools->deactivate();else tools->activate();
          for(auto [entry,action]:tool_items){const bool disabled=v->committing||v->solving||!v->topology||(action==4&&!v->can_undo)||(action==5&&!v->can_redo)||(action==16&&(!v->can_restore_paint_source||v->validating));tools->mode(entry,disabled?FL_MENU_INACTIVE:0);}}
        if(buttons.size()>14){
          buttons[14]->copy_label(compact_tools?"Keep normal":v->paint_sampling_available&&v->normal_sampling_available?"Keep paint + normal":"Keep normal detail");
          buttons[14]->value(v->retain_normal_sampling&&!v->retain_paint_sampling);
          if(v->retain_paint_sampling||!v->normal_sampling_available||v->normal_sampling_required||v->validating||v->committing||v->solving||!v->topology)buttons[14]->deactivate();
          else buttons[14]->activate();
        }
        if(buttons.size()>15){buttons[15]->value(v->retain_paint_sampling);
          if(!v->paint_sampling_available||v->paint_sampling_required||v->validating||v->committing||v->solving||!v->topology)buttons[15]->deactivate();else buttons[15]->activate();}
        if(buttons.size()>16&&buttons[16]&&(!v->can_restore_paint_source||v->validating||v->committing||v->solving||!v->topology))buttons[16]->deactivate();
        if(buttons[4]){if(v->can_undo&&!v->committing&&!v->solving)buttons[4]->activate();else buttons[4]->deactivate();}
        if(buttons[5]){if(v->can_redo&&!v->committing&&!v->solving)buttons[5]->activate();else buttons[5]->deactivate();}
      }
      canvas.redraw();
    };
    struct Labels {
      const char *label;
      UvAction action;
      float value;
    };
    const Labels items[] = {{"Scale -", UvAction::Scale, .9f},
                            {"Scale +", UvAction::Scale, 1.1f},
                            {"Turn -", UvAction::Rotate, -.2617994f},
                            {"Turn +", UvAction::Rotate, .2617994f},
                            {"Undo", UvAction::Undo, 0},
                            {"Redo", UvAction::Redo, 0},
                            {"Mode", UvAction::VertexMode, 0},
                            {"Pin/unpin", UvAction::Pin, 0},
                            {"Relax", UvAction::Relax, 0},
                            {"Pack", UvAction::Pack, 0},
                            {"Seam", UvAction::Seam, 0},
                            {"Next", UvAction::Next, 0},
                            {"Unwrap", UvAction::Conformal, 0},
                            {"Stitch", UvAction::Stitch, 0},
                            {"Keep normal detail",UvAction::RetainNormals,0},
                            {"Keep paint detail",UvAction::RetainPaint,0},
                            {"Restore UV + paint",UvAction::RestorePaintSource,0}};
    Fl_Button cancel(width / 2 - 180, height - row + 4, 160, row - 8, "Cancel"),
        apply(width / 2 + 20, height - row + 4, 160, row - 8, "Apply");
    auto callback=[](Fl_Widget *,void *ptr){
      auto &c=*static_cast<Command *>(ptr);
      try{c.doc->edit_uv(c.action,c.value);auto v=c.doc->frame().state->uv;if(!v)return;
        c.status->copy_label(v->valid?(v->vertices?"Vertex mode":"Island mode"):v->error.c_str());
        if(v->valid&&!v->solving&&!v->committing)c.apply->activate();else c.apply->deactivate();c.canvas->redraw();
      }catch(const std::exception &e){c.status->copy_label(e.what());}
    };
    buttons.resize(std::size(items),nullptr);
    if(compact_tools){tools=new Fl_Menu_Button(4,4,width/4-8,row-8,"Tools");tools->textfont(dx::font);tools->textsize(dx::size);}
    for(size_t i=0;i<std::size(items);++i){
      auto c=std::make_unique<Command>(Command{&doc,&canvas,&status,&apply,items[i].action,items[i].value});
      if(compact_tools&&(i<14||i==16))tool_items.push_back({tools->add(items[i].label,0,callback,c.get()),i});
      else{
        Fl_Button *button=nullptr;
        if(compact_tools){const int x=i==14?width/4:width*5/8,w=i==14?width*3/8:width-width*5/8;button=new Fl_Check_Button(x+4,4,w-8,row-8,i==14?"Keep normal":"Keep paint");}
        else{const int col=i==15?4:i==16?2:i%6,y=(i==16?3:int(i/6))*row;button=new Fl_Button(col*width/6+4,y+4,(i>=14?2:1)*width/6-8,row-8,items[i].label);if(i==14||i==15)button->type(FL_TOGGLE_BUTTON);}
        buttons[i]=button;button->tooltip(items[i].label);button->callback(callback,c.get());
      }
      commands.push_back(std::move(c));
    }
    struct Result {
      Fl_Window *window;
      Document *doc;
    } result{&window, &doc};
    cancel.callback(
        [](Fl_Widget *, void *p) { static_cast<Result *>(p)->window->hide(); },
        &result);
    apply.callback(
        [](Fl_Widget *, void *p) {
          auto &r = *static_cast<Result *>(p);
          auto view = r.doc->frame().state->uv;
          if (view && view->valid && !view->solving && !view->committing) {
            try {
              r.doc->end_uv(true);
            } catch (const std::exception &e) {
              r.doc->report_error(e.what());
            }
          }
        },
        &result);
    window.end();
    window.resizable(canvas);
    window.size_range(std::min(640,width),std::min(480,height));
    window.set_modal();
    dx::style(&window);
    refresh();
    window.show();
    while (window.shown()) {
      Fl::wait(.05);
      refresh();
      if (auto view = doc.frame().state->uv; view && view->valid && !view->solving && !view->committing)
        apply.activate();
      else
        apply.deactivate();
    }
    doc.end_uv(false);
  } catch (...) {
    doc.end_uv(false);
    throw;
  }
}
} // namespace dome
