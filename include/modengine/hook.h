#pragma once


namespace modengine {

/**
 * Storing a list of function pointers as void* is undefined behaviour in C++, however, casting between
 * function pointers of different types is completely legal.
 */
using GenericFunction = void ();

template <class F>
struct Hook;

template <typename R, typename ... Args>
struct Hook<R(Args...)> {
private:
    using Func = R(Args...);
public:

    Hook()
        : original(nullptr)
        , replacement(nullptr)
        , applied(false)
    {
    }

    Hook(Func* _original, Func* _replacement)
        : original(_original)
        , replacement(_replacement)
        , applied(false)
    {
    }

    Hook(uintptr_t original, Func* replacement)
        :
        Hook((Func*)original, replacement)
    {}

    ~Hook()
    {
    }

    Func* original;
    Func* replacement;
    bool applied;
};


typedef enum {
    SCAN_FUNCTION, // The scanned result is the beginning of the target function
    SCAN_CALL_INST, // The scanned result is a call instruction to the target function
} HookScanMode;

}