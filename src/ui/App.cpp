#include "App.h"
#include "Shell.h"
#include "../core/storage/ColdBlock.h"

#include "Widgets.h"

#include <cstdio>
#include <cstdlib>

namespace jacce::ui {

size_t PagedApp::pageBytes() const {
    return stack_.capacity()*sizeof(Page)+tasks::bytes(cold_);
}
void PagedApp::freePages() {
    if(root_) return;
    if(!cold_.empty())shell::backend().pageCache(id(),cold_,false);
    aging_=dirty_=navigated_=false;
    std::vector<Page>().swap(stack_);
    std::string().swap(cold_);
}

std::string PagedApp::pageImage()const{
    std::string out="PG01";
    for(auto& p:stack_)for(int32_t v:{int32_t(p.kind),int32_t(p.arg),int32_t(p.scroll),int32_t(p.focus)})
        for(int i=0;i<4;i++)out+=char(uint32_t(v)>>(8*i));
    return out;
}
void PagedApp::ageState(uint32_t now){
    if(!aging_||root_||uint32_t(now-closedAt_)<=86400000u)return;
    aging_=false;
    if(stack_.empty()||stack_.size()>250)return;
    cold_=cold::pack(pageImage());
    shell::backend().pageCache(id(),cold_,true);
    // Keep a small compressed fallback if the SD is removed while suspended.
    std::vector<Page>().swap(stack_);
}
void PagedApp::restorePages(){
    if(cold_.empty())return;
    shell::backend().pageCache(id(),cold_,false);
    std::string raw;
    if(cold::packed(cold_.data(),cold_.size()))cold::unpack(cold_,raw,4096);
    else raw.swap(cold_);
    cold_.clear();
    if(raw.compare(0,4,"PG01")||(raw.size()-4)%16)return;
    for(size_t at=4;at<raw.size();){
        auto read32=[&](){uint32_t n=0;for(int j=0;j<4;j++)n|=uint32_t(uint8_t(raw[at++]))<<(8*j);return n;};
        stack_.push_back(Page{int(read32()),read32(),lv_coord_t(read32()),int(read32())});
    }
}
void PagedApp::onStart(lv_obj_t* root) {
    aging_=false;
    restorePages();
    root_ = root;
    if (stack_.empty()) stack_.push_back(Page{});
    navigated_ = true;
    dirty_ = false;
    rebuild();
}

void PagedApp::onStop() {
    if(!navigated_){save();if(!stack_.empty())leaving(stack_.back());}
    root_ = nullptr;
    body_ = nullptr;
    closedAt_=shell::uptimeMs();aging_=true;
    dirty_ = false;
}

void PagedApp::save() {
    if (!root_ || stack_.empty()) return;
    Page& p = stack_.back();
    p.scroll = body_ ? lv_obj_get_scroll_y(body_) : 0;
    p.focus = w::focusedIndex();
}

void PagedApp::navigateFrom() {
    if (!navigated_) {
        save();
        if (root_ && !stack_.empty()) leaving(stack_.back());
    }
    navigated_ = true;
    dirty_ = true;
}

void PagedApp::push(int kind, uint32_t arg) {
    navigateFrom();
    stack_.push_back(Page{kind, arg});
}

void PagedApp::replace(int kind, uint32_t arg) {
    navigateFrom();
    if (!stack_.empty()) stack_.pop_back();
    stack_.push_back(Page{kind, arg});
}

void PagedApp::reset(int kind, uint32_t arg) {
    navigateFrom();
    // Explicit navigation supersedes a previously archived page stack.
    cold_.clear();
    stack_.clear();
    stack_.push_back(Page{kind, arg});
}

bool PagedApp::onBack() {
    if (stack_.size() <= 1) return false;
    navigateFrom();
    stack_.pop_back();
    return true;
}

void PagedApp::tick(uint32_t) {
    if (!dirty_ || !root_) return;
    dirty_ = false;
    rebuild();
}

void PagedApp::rebuild() {
    tasks::Scope memory(memoryId);
    if (!navigated_) {
        save();
        leaving(stack_.back());
    }
    navigated_ = false;
    lv_obj_clean(root_);
    body_ = nullptr;
    w::newPageGroup();
    const Page p = stack_.back();
    build(root_, p);
    if (body_ && p.scroll > 0) {
        lv_obj_update_layout(body_);
        lv_obj_scroll_to_y(body_, p.scroll, LV_ANIM_OFF);
    }
    w::focusIndex(p.focus);

    if (body_ && std::getenv("JACCE_UI_AUDIT")) {
        lv_obj_update_layout(body_);
        std::printf("[audit] page %d arg %lu: body %d px, overflow %d px\n", p.kind,
                    (unsigned long)p.arg, int(lv_obj_get_height(body_)),
                    int(lv_obj_get_scroll_bottom(body_) + lv_obj_get_scroll_y(body_)));
        std::fflush(stdout);
    }
}

}
