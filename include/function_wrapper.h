#ifndef GUARD_FUNCTION_WRAPPER_H
#define GUARD_FUNCTION_WRAPPER_H
#include <algorithm>
#include <memory>
#include <utility>

class function_wrapper {
public:
    template <class F>
    function_wrapper(F&& f) : impl(new impl_type<F>(std::move(f))) {}
    function_wrapper() = default;
    function_wrapper(function_wrapper&& other) : impl(std::move(other.impl)) {}
    function_wrapper& operator=(function_wrapper&& rhs) {
        impl = std::move(rhs.impl);
        return *this;
    }
    function_wrapper(function_wrapper&) = delete;
    function_wrapper& operator=(function_wrapper&) = delete;
    void operator()() { impl->call(); }

private:
    struct impl_base {
        virtual void call() = 0;
        virtual ~impl_base() {}
    };
    template <class F> struct impl_type : impl_base {
        F f;
        impl_type(F&& f) : f(std::move(f)) {}
        void call() { f(); }
    };
    std::unique_ptr<impl_base> impl;
};
#endif // !GUARD_FUNCTION_WRAPPER_H
