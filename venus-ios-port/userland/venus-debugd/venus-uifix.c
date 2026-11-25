/*
 * libvenus-uifix.dylib: fixes iOS 16 portrait keyboard geometry on wide-screen
 * Xiaomi Mi 11 venus (1440x3200 @3x = 480pt > Apple's 414pt PortraitTruffle
 * keyboard template width).
 *
 * Without this fix:
 *  1. +[UIKeyboardLayoutStar keyboardSizeForInputMode:screenTraits:keyboardType:]
 *     returns width=414pt while the stretched keyplane is 480pt wide, shifting
 *     QWERTY/Pinyin/Emoji keyboards right by +33pt (+99px) and clipping p /
 *     Backspace / Return off the right edge.
 *  2. Tapping 123 (More-Key) calls setKeyplaneName:@"numbers-and-punctuation",
 *     which notifies _didChangeKeyplaneWithContext: with sizeDidChange=YES
 *     (480 != 414), triggering -[UIKeyboardImpl setFrame:] -> updateLayout ->
 *     setToInitialKeyplane, immediately resetting back to alphabetic letters on
 *     the same microsecond.
 *
 * Links ONLY /usr/lib/libSystem.B.dylib (zero UIKit/ObjC link dependencies) and
 * activates only when UIKitCore is loaded in the process.
 */
#include <CoreGraphics/CGGeometry.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void *(*objc_getClass_t)(const char *);
typedef void *(*sel_registerName_t)(const char *);
typedef void *(*class_getClassMethod_t)(void *, void *);
typedef void *(*method_getImplementation_t)(void *);
typedef void *(*method_setImplementation_t)(void *, void *);
typedef double (*msgSend_double_t)(void *, void *);
typedef long (*msgSend_long_t)(void *, void *);
typedef bool (*msgSend_bool_t)(void *, void *);
typedef CGSize (*kbSize_imp_t)(void *, void *, void *, void *, long);

static kbSize_imp_t g_orig_kbSize = NULL;
static void *g_sel_keyboardWidth = NULL;
static void *g_sel_idiom = NULL;
static void *g_sel_isFloating = NULL;
static void *g_sel_isMinor = NULL;
static void *g_msgSend = NULL;
static volatile int g_hooked = 0;

static CGSize
venus_keyboardSizeForInputMode(void *self, void *cmd, void *mode, void *traits, long kbType)
{
	CGSize sz = g_orig_kbSize(self, cmd, mode, traits, kbType);
	if (traits && g_msgSend && sz.width > 0.0) {
		long idiom = ((msgSend_long_t)g_msgSend)(traits, g_sel_idiom);
		bool floating = ((msgSend_bool_t)g_msgSend)(traits, g_sel_isFloating);
		bool minor = ((msgSend_bool_t)g_msgSend)(traits, g_sel_isMinor);
		if (idiom == 0 && !floating && minor) {
			double kw = ((msgSend_double_t)g_msgSend)(traits, g_sel_keyboardWidth);
			if (kw > sz.width && kw <= 600.0) {
				sz.width = kw;
			}
		}
	}
	return sz;
}

static void
try_hook_uikit(void)
{
	if (g_hooked) return;
	if (!dlopen("/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore", RTLD_NOLOAD)) {
		return;
	}
	void *objc = dlopen("/usr/lib/libobjc.A.dylib", RTLD_NOLOAD);
	if (!objc) return;

	objc_getClass_t fn_getClass = (objc_getClass_t)dlsym(objc, "objc_getClass");
	sel_registerName_t fn_sel = (sel_registerName_t)dlsym(objc, "sel_registerName");
	class_getClassMethod_t fn_getCM = (class_getClassMethod_t)dlsym(objc, "class_getClassMethod");
	method_getImplementation_t fn_getIMP = (method_getImplementation_t)dlsym(objc, "method_getImplementation");
	method_setImplementation_t fn_setIMP = (method_setImplementation_t)dlsym(objc, "method_setImplementation");
	void *fn_msgSend = dlsym(objc, "objc_msgSend");
	if (!fn_getClass || !fn_sel || !fn_getCM || !fn_getIMP || !fn_setIMP || !fn_msgSend) {
		return;
	}

	void *cls = fn_getClass("UIKeyboardLayoutStar");
	if (!cls) return;
	void *sel = fn_sel("keyboardSizeForInputMode:screenTraits:keyboardType:");
	void *m = fn_getCM(cls, sel);
	if (!m) return;

	g_sel_keyboardWidth = fn_sel("keyboardWidth");
	g_sel_idiom = fn_sel("idiom");
	g_sel_isFloating = fn_sel("isFloating");
	g_sel_isMinor = fn_sel("isKeyboardMinorEdgeWidth");
	g_msgSend = fn_msgSend;
	g_orig_kbSize = (kbSize_imp_t)fn_getIMP(m);
	fn_setIMP(m, (void *)venus_keyboardSizeForInputMode);
	g_hooked = 1;
}

static void
on_image_added(const struct mach_header *mh, intptr_t slide)
{
	(void)mh;
	(void)slide;
	if (!g_hooked) {
		try_hook_uikit();
	}
}

__attribute__((constructor))
static void
venus_uifix_init(void)
{
	try_hook_uikit();
	if (!g_hooked) {
		_dyld_register_func_for_add_image(on_image_added);
	}
}
