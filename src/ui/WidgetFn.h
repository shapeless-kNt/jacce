#pragma once

#include <cstddef>
#include <cstring>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

namespace jacce::ui::w {

// Only the interface consumed by widgets. As in libstdc++, small trivial
// closures travel by value. They never need a type-specific copy/destructor.
// The LVGL event dispatcher deliberately copies its callback before invocation:
// the handler may delete the originating object (and its stored callback).
class Fn {
    using Member = void (Fn::*)();
    struct Storage {
        alignas(Member) unsigned char bytes[sizeof(Member)];
        template<class T> T& object() {
            return *std::launder(reinterpret_cast<T*>(bytes));
        }
    };
    using Invoke = void (*)(Storage&);
    using Manage = void (*)(Storage&, Storage*);
    mutable Storage data_;
    Invoke invoke_ = nullptr;
    Manage manage_ = nullptr;

    template<class T> static void manage(Storage& src, Storage* dest) {
        T* p = src.object<T*>();
        if (dest) ::new (dest->bytes) T*(new T(*p));
        else delete p;
    }

public:
    Fn() noexcept = default;
    Fn(std::nullptr_t) noexcept {}
    template<class F, class T = std::decay_t<F>,
             std::enable_if_t<!std::is_same_v<T, Fn> && std::is_invocable_v<T&>, int> = 0>
    Fn(F&& f) {
        if constexpr (std::is_pointer_v<std::remove_reference_t<F>> || std::is_same_v<T, std::function<void()>>)
            if (!f) return;
        if constexpr (std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(Storage)
                      && alignof(T) <= alignof(Storage)) {
            ::new (data_.bytes) T(std::forward<F>(f));
            invoke_ = [](Storage& s) { s.object<T>()(); };
        } else {
            ::new (data_.bytes) T*(new T(std::forward<F>(f)));
            invoke_ = [](Storage& s) { (*s.object<T*>())(); };
            manage_ = manage<T>;
        }
    }
    Fn(const Fn& f) : invoke_(f.invoke_), manage_(f.manage_) {
        // Inline closures are trivially copyable implicit-lifetime objects.
        if (manage_) manage_(f.data_, &data_);
        else std::memcpy(data_.bytes, f.data_.bytes, sizeof data_.bytes);
    }
    Fn(Fn&& f) noexcept : invoke_(f.invoke_), manage_(f.manage_) {
        std::memcpy(data_.bytes, f.data_.bytes, sizeof data_.bytes);
        f.invoke_ = nullptr;
        f.manage_ = nullptr;
    }
    Fn& operator=(Fn f) noexcept {
        if (manage_) manage_(data_, nullptr);
        std::memcpy(data_.bytes, f.data_.bytes, sizeof data_.bytes);
        invoke_ = f.invoke_;
        manage_ = f.manage_;
        f.manage_ = nullptr;
        return *this;
    }
    ~Fn() { if (manage_) manage_(data_, nullptr); }
    explicit operator bool() const noexcept { return invoke_ != nullptr; }
    void operator()() const {
        if (!invoke_) return std::function<void()>{}();
        invoke_(data_);
    }
};
static_assert(sizeof(Fn) <= sizeof(std::function<void()>));
static_assert(sizeof(void*) <= sizeof(void (Fn::*)()));
static_assert(alignof(void*) <= alignof(void (Fn::*)()));

} // namespace jacce::ui::w
