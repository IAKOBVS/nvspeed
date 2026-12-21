#ifndef MACROS_H
#	define MACROS_H 1

#	include <assert.h>

/**
 * @brief Compile a statement only in DEBUG builds.
 *
 * @pre x is a single statement whose debug-only side effects are intentional.
 * @param x Statement to evaluate when DEBUG is defined.
 * @return void The expansion produces no value.
 * @post DEBUG builds evaluate x; non-DEBUG builds erase it.
 * @par Side Effects:
 *   In DEBUG builds, x is evaluated (typically stderr diagnostics).
 * @par Threading and Reentrancy:
 *   Inherits the behavior of x; the macro itself keeps no state.
 *
 * @note Debug-only helper; no global state is modified by the macro itself.
 * @anchor spec_macro_DBG
 */
#	ifdef DEBUG
#		define DBG(x) (x)
#	else
#		define DBG(x)
#	endif

/**
 * @brief Name the enclosing function for assertion diagnostics.
 *
 * @pre None.
 * @return const char * __ASSERT_FUNCTION when available, otherwise __func__.
 * @post Expansion is a string expression usable in diagnostics.
 * @par Side Effects:
 *   None.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Used by DIE and DIE_GRACEFUL to identify the failing function.
 * @anchor spec_macro_ASSERT_FUNC
 */
#	ifdef __ASSERT_FUNCTION
#		define ASSERT_FUNC __ASSERT_FUNCTION
#	else
#		define ASSERT_FUNC __func__
#	endif

/**
 * @brief Assert a contract in debug builds.
 *
 * Evaluates cond exactly once when ENABLE_ASSERTS is defined. Asserts are off
 * by default: release builds do not define it, and test/debug builds opt in
 * with ENABLE_ASSERTS. Otherwise the condition is not evaluated and the
 * expansion is ((void)0), so callers must not rely on cond for side effects.
 *
 * @pre cond is a scalar expression with no side effects.
 * @param cond Contract condition expected to be true.
 * @return void The expansion produces no value.
 * @post Assert-enabled builds abort with file:line:function and the failed
 *   expression on stderr when cond is false; gated-off builds have no runtime
 *   effect.
 * @par Side Effects:
 *   Assert-enabled builds only: writes diagnostics to stderr and aborts on
 *   failure.
 * @par Threading and Reentrancy:
 *   Inherits the behavior of cond; the macro itself keeps no state.
 *
 * @note Never place side effects inside cond; they disappear when asserts are
 *   gated off.
 * @anchor spec_macro_NVSPEED_ASSERT
 */
#	if defined(ENABLE_ASSERTS)
#		define NVSPEED_ASSERT(cond) assert(cond)
#	else
#		define NVSPEED_ASSERT(cond) ((void)0)
#	endif

/**
 * @brief Print fatal diagnostics and terminate without cleanup.
 *
 * @pre stderr is writable; nv_ret is a valid NVML status or zero.
 * @param nvmlReturn_t nv_ret NVML status reported in the diagnostic.
 * @return void The expansion does not return.
 * @post Process has terminated with EXIT_FAILURE via _Exit.
 * @par Side Effects:
 *   Writes file/line/function and NVML error text to stderr; calls _Exit.
 * @par Threading and Reentrancy:
 *   Not reentrant; terminates the process and performs no cleanup.
 *
 * @note Uses _Exit so atexit handlers and cleanup are not run.
 * @anchor spec_macro_DIE
 */
#	define DIE(nv_ret)                                                                \
		do {                                                                       \
			fprintf(stderr, "%s:%d:%s\n", __FILE__, __LINE__, ASSERT_FUNC);    \
			if (nv_ret)                                                        \
				fprintf(stderr, "nvspeed: %s\n", nvmlErrorString(nv_ret)); \
			_Exit(EXIT_FAILURE);                                               \
		} while (0)

/**
 * @brief Print diagnostics, run nv_exit cleanup, and terminate.
 *
 * @pre stderr is writable; nv_exit is declared before use.
 * @param nvmlReturn_t nv_ret NVML status passed to nv_exit.
 * @return void The expansion does not return.
 * @post Process has terminated after nv_cleanup side effects.
 * @par Side Effects:
 *   Writes file/line/function to stderr; calls nv_exit for cleanup and exit.
 * @par Threading and Reentrancy:
 *   Not reentrant; mutates global cleanup state through nv_exit.
 *
 * @note Preferred fatal path when NVML/runtime cleanup is required.
 * @anchor spec_macro_DIE_GRACEFUL
 */
#	define DIE_GRACEFUL(nv_ret)                                                    \
		do {                                                                    \
			fprintf(stderr, "%s:%d:%s\n", __FILE__, __LINE__, ASSERT_FUNC); \
			nv_exit(nv_ret);                                          \
		} while (0)

/**
 * @brief Probe compiler support for a builtin at preprocessing time.
 *
 * @pre name is a preprocessing token naming a compiler builtin.
 * @param name Builtin token to probe.
 * @return int 1 when the builtin is available, otherwise 0.
 * @post Expansion is a compile-time integer constant.
 * @par Side Effects:
 *   None; preprocessing only.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Falls back to __glibc_has_builtin, __has_builtin, or 0.
 * @anchor spec_macro_HAS_BUILTIN
 */
#	ifdef __glibc_has_builtin
#		define HAS_BUILTIN(name) __glibc_has_builtin(name)
#	elif defined __has_builtin
#		define HAS_BUILTIN(name) __has_builtin(name)
#	else
#		define HAS_BUILTIN(name) 0
#	endif /* has_builtin */

/**
 * @brief Hint that a condition is expected to be true.
 *
 * @pre x is a scalar expression.
 * @param x Condition to evaluate.
 * @return int The value of x (compiler may apply a branch hint).
 * @post x is evaluated exactly once.
 * @par Side Effects:
 *   Only those of evaluating x.
 * @par Threading and Reentrancy:
 *   Pure expression wrapper; safe when x is safe.
 *
 * @note Falls back to the plain expression when no builtin is available.
 * @anchor spec_macro_likely
 */
/**
 * @brief Hint that a condition is expected to be false.
 *
 * @pre x is a scalar expression.
 * @param x Condition to evaluate.
 * @return int The value of x (compiler may apply a branch hint).
 * @post x is evaluated exactly once.
 * @par Side Effects:
 *   Only those of evaluating x.
 * @par Threading and Reentrancy:
 *   Pure expression wrapper; safe when x is safe.
 *
 * @note Falls back to the plain expression when no builtin is available.
 * @anchor spec_macro_unlikely
 */
#	if defined __glibc_unlikely && defined __glibc_likely
#		define likely(x)   __glibc_likely(x)
#		define unlikely(x) __glibc_unlikely(x)
#	elif ((defined __GNUC__ && (__GNUC__ >= 3)) || defined __clang__) && HAS_BUILTIN(__builtin_expect)
#		define likely(x)   __builtin_expect((x), 1)
#		define unlikely(x) __builtin_expect((x), 0)
#	else
#		define likely(x)   (x)
#		define unlikely(x) (x)
#	endif /* unlikely */

/**
 * @brief Report whether nanosleep is available in the translation unit.
 *
 * @pre None.
 * @return int 1 when POSIX.1b nanosleep is exposed, otherwise 0.
 * @post Expansion is a compile-time integer constant.
 * @par Side Effects:
 *   None; preprocessing only.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Guards compile-time selection, not runtime availability.
 * @anchor spec_macro_HAVE_NANOSLEEP
 */
#	if defined _POSIX_C_SOURCE && _POSIX_C_SOURCE >= 199309L
#		define HAVE_NANOSLEEP 1
#	else
#		define HAVE_NANOSLEEP 0
#	endif /* Posix 199309L */

/**
 * @brief Probe compiler support for a function or type attribute.
 *
 * @pre attr is a preprocessing token naming a compiler attribute.
 * @param attr Attribute token to probe.
 * @return int 1 when the attribute is available, otherwise 0.
 * @post Expansion is a compile-time integer constant.
 * @par Side Effects:
 *   None; preprocessing only.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Falls back to __glibc_has_attribute, __has_attribute, or 0.
 * @anchor spec_macro_HAS_ATTRIBUTE
 */
#	ifdef __glibc_has_attribute
#		define HAS_ATTRIBUTE(attr) __glibc_has_attribute(attr)
#	elif defined __has_attribute
#		define HAS_ATTRIBUTE(attr) __has_attribute(attr)
#	else
#		define HAS_ATTRIBUTE(attr) 0
#	endif /* has_attribute */

/**
 * @brief Count elements of a fixed-size array.
 *
 * @pre X is an array with known compile-time size (not a decayed pointer).
 * @param X Array whose element count is requested.
 * @return size_t Number of elements in X.
 * @post Expansion is a compile-time constant for fixed-size arrays.
 * @par Side Effects:
 *   None; X is not evaluated.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Silent pointer decay yields a wrong count; callers must pass arrays.
 * @anchor spec_macro_LEN
 */
#define LEN(X)       (sizeof(X) / sizeof(X[0]))

/**
 * @brief Pass a string literal and its length as two arguments.
 *
 * @pre s is a string literal, not a runtime char pointer.
 * @param s String literal to forward.
 * @return void Expansion yields the literal followed by its length.
 * @post Callers receive both the bytes and the length excluding the NUL.
 * @par Side Effects:
 *   None; s is not evaluated at runtime.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Used by nv_mode_setup when writing curve names.
 * @anchor spec_macro_S_LITERAL
 */
#define S_LITERAL(s) s, S_LEN(s)

/**
 * @brief Length of a string literal excluding its terminating NUL.
 *
 * @pre s is a string literal, not a runtime char pointer.
 * @param s String literal to measure.
 * @return size_t Number of characters in s before the NUL.
 * @post Expansion is a compile-time constant.
 * @par Side Effects:
 *   None; s is not evaluated at runtime.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Runtime pointers would report pointer-size minus one instead.
 * @anchor spec_macro_S_LEN
 */
#define S_LEN(s)     (sizeof(s) - 1)

/**
 * @brief Select the compiler's inline keyword spelling.
 *
 * @pre None.
 * @return void Expansion is a keyword token, possibly empty.
 * @post Expansion is valid in a C declaration specifier sequence.
 * @par Side Effects:
 *   None; preprocessing only.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Overridable with ATTR_INLINE_ for non-C99 builds.
 * @anchor spec_macro_ATTR_INLINE_
 */
#	ifndef ATTR_INLINE_
#		ifdef __inline
#			define ATTR_INLINE_ __inline
#		elif (defined __cplusplus || (defined __STDC_VERSION__ && __STDC_VERSION__ >= 199901L))
#			define ATTR_INLINE_ inline
#		else
#			define ATTR_INLINE_
#		endif
#	endif

/**
 * @brief Request forced inlining when the compiler supports it.
 *
 * @pre ATTR_INLINE_ is defined before this macro is expanded.
 * @return void Expansion is zero or more declaration specifier tokens.
 * @post Expansion is valid in a C declaration specifier sequence.
 * @par Side Effects:
 *   None; preprocessing only.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Falls back to plain ATTR_INLINE_ when forced inlining is unavailable.
 * @anchor spec_macro_ATTR_INLINE
 */
#	ifdef __always_inline
#		define ATTR_INLINE __always_inline
#	elif HAS_ATTRIBUTE(__always_inline__)
#		define ATTR_INLINE __attribute__((__always_inline__)) ATTR_INLINE_
#	else
#		define ATTR_INLINE
#	endif

#endif /* MACROS_H */
