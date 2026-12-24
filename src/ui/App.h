#pragma once

#include <cstdint>
#include <vector>

#include "Backend.h"
#include "lvgl.h"

namespace jacce::ui {

class App {
public:
    virtual ~App() = default;

    virtual const char* id() const = 0;
    virtual const char* name() const = 0;
    virtual const char* icon() const = 0;
    virtual char shortcut() const = 0;
    virtual uint32_t badge() const { return 0; }

    virtual bool available() const { return true; }

    virtual void onStart(lv_obj_t* root) = 0;
    virtual void onResume() {}
    virtual void onPause() {}
    virtual void ageState(uint32_t) {}
    virtual void background(uint32_t, bool) {}
    virtual void onStop() {}
    virtual void onChange(const Change&) {}

    virtual bool onBack() { return false; }
    virtual bool onKey(uint32_t) { return false; }
    virtual bool onTouchKey(unsigned) { return false; }
    virtual bool onAction() { return false; }
    virtual void tick(uint32_t  ) {}

    virtual void openItem(uint32_t  ) {}
    virtual void newContact(const model::Contact&) {}
    virtual void openMessage(uint32_t conversation, uint32_t) { openItem(conversation); }
};

class PagedApp : public App {
public:
    void onStart(lv_obj_t* root) override;
    void ageState(uint32_t) override;
    void onResume() override { invalidate(); }
    void onStop() override;
    bool onBack() override;
    void tick(uint32_t now_ms) override;

protected:
    struct Page {
        int kind = 0;
        uint32_t arg = 0;
        lv_coord_t scroll = 0;
        int focus = -1;
    };

    void push(int kind, uint32_t arg = 0);
    void replace(int kind, uint32_t arg = 0);
    void reset(int kind, uint32_t arg = 0);
    void invalidate() { dirty_ = true; }
    bool isOpen() const { return root_ != nullptr; }
    const Page& top() const { return stack_.back(); }

    virtual void build(lv_obj_t* root, const Page& p) = 0;
    virtual void leaving(const Page&) {}

    lv_obj_t* body_ = nullptr;

private:
    void save();
    void navigateFrom();
    void rebuild();

    lv_obj_t* root_ = nullptr;
    std::vector<Page> stack_;
    uint32_t closedAt_=0;
    bool aging_=false;
    std::string cold_;
    std::string pageImage() const;
    void restorePages();
    bool dirty_ = false;
    bool navigated_ = false;
};

namespace apps {

std::vector<App*> createAll();
}

}
