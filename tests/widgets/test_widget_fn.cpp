#include "WidgetFn.h"
#include <cassert>
#include <memory>
#include <string>
#include <vector>

using jacce::ui::w::Fn;
int main() {
    Fn empty, nil(nullptr);
    void (*nullfn)() = nullptr;
    assert(!empty && !nil && !Fn(nullfn));
#if defined(__cpp_exceptions)
    try { empty(); assert(false); } catch (const std::bad_function_call&) {}
#endif
    int observed = 0;
    Fn tiny = [&observed] { ++observed; };
    for (int i=0;i<8;i++) { Fn copy=tiny; tiny=std::move(copy); tiny(); }
    assert(observed==8);
    tiny=nullptr;
    assert(!tiny);
    Fn simple = [&observed, n=0]() mutable { observed = ++n; };
    auto other = simple;
    simple(); simple(); assert(observed == 2);
    other(); assert(observed == 1);
    auto third = std::move(simple);
    assert(!simple && third);
    third(); assert(observed == 3);
    other = third;
    other(); assert(observed == 4);
    std::weak_ptr<int> weak;
    {
        auto token = std::make_shared<int>(17);
        weak = token;
        Fn owner = [token, &observed, text=std::string(100,'x')]() mutable {
            observed = *token + int(text.size());
            text.push_back('y');
        };
        token.reset();
        Fn copied = owner;
        owner(); owner(); assert(observed == 118);
        copied(); assert(observed == 117);
        std::vector<Fn> buttons(10, copied);
        assert(weak.use_count() == 12);
        buttons.push_back(std::move(owner));
        assert(!owner && weak.use_count() == 12);
        copied = nullptr;
        assert(weak.use_count() == 11);
        buttons.back()(); assert(observed == 119);
        buttons[0] = third;
        assert(weak.use_count() == 10);
        buttons[0](); assert(observed == 4);
    }
    assert(weak.expired());
    // Widget may be destroyed from within its own event handler.
    std::unique_ptr<Fn> widget;
    widget = std::make_unique<Fn>([&widget, &observed, n=std::string(19, 'a')] {
        widget.reset();
        observed = int(n.size());
    });
    auto dispatch = *widget;
    dispatch();
    assert(!widget && observed == 19);
}
