/** @file scim_input_pad.cpp
 */

/*
 * Smart Common Input Method
 * 
 * Copyright (c) 2005 James Su <suzhe@tsinghua.org.cn>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * $Id: scim_input_pad.cpp,v 1.12 2005/11/21 06:40:31 suzhe Exp $
 *
 */


#include <wctype.h>
#include <unistd.h>
#include <gtk/gtk.h>
#include <config.h>
#ifdef SCIM_INPUT_PAD_HAVE_X11
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#endif
#include "scim_input_group.h"

#define scim_module_init input_pad_LTX_scim_module_init
#define scim_module_exit input_pad_LTX_scim_module_exit
#define scim_helper_module_number_of_helpers input_pad_LTX_scim_helper_module_number_of_helpers
#define scim_helper_module_get_helper_info input_pad_LTX_scim_helper_module_get_helper_info
#define scim_helper_module_run_helper input_pad_LTX_scim_helper_module_run_helper

#define SCIM_INPUT_PAD_ICON                             (SCIM_ICONDIR "/input-pad.png")
#define SCIM_CONFIG_HELPER_INPUT_PAD_SHOW_PREVIEW       "/Helper/InputPad/ShowPreview"
#define SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_SIZE       "/Helper/InputPad/PreviewSize"
#define SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_DELAY      "/Helper/InputPad/PreviewDelay"
#define SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_GROUP      "/Helper/InputPad/CurrentGroup"
#define SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_TABLE      "/Helper/InputPad/CurrentTable"
#define SCIM_CONFIG_HELPER_INPUT_PAD_ENABLE_REPEAT      "/Helper/InputPad/EnableRepeat"
#define SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_DELAY       "/Helper/InputPad/RepeatDelay"
#define SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_FREQUENCY   "/Helper/InputPad/RepeatFrequency"
#define SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_XPOS   "/Helper/InputPad/MainWindowXPos"
#define SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_YPOS   "/Helper/InputPad/MainWindowYPos"

// Relative to scim_get_user_state_dir (); older versions kept it in
// ~/.scim, which is still read when there's no state file.
#define SCIM_RECENTLY_USED_PAD_FILE                     "/input-pad-recently-used.pad"

static GtkWidget *create_table_page (GtkWidget *table_widget, const InputTablePointer &table, size_t start, size_t n, bool recently);
static GtkWidget *create_group_page (const InputGroupPointer &group);
static GtkWidget *create_recently_used_group_page ();
static GtkWidget *create_group_notebook (const std::vector <InputGroupPointer> &groups);
static gboolean   main_window_close_request_callback (GtkWindow *window, gpointer data);
static gboolean   create_table_idle_func (gpointer data);
static gboolean   show_preview_timeout (gpointer data);
static void       hide_preview ();
static void       send_button_content (GtkButton *button);
static void       add_button_content_to_recently_used (GtkButton *button);
static void       button_pressed_callback (GtkButton *button, gpointer user_data);
static void       button_released_callback (GtkButton *button, gpointer user_data);
static void       options_button_clicked_callback (GtkButton *button, gpointer user_data);
static void       options_checkbox_toggled_callback (GtkCheckButton *checkbutton, gpointer user_data);
static gboolean   button_repeat_timeout (gpointer data);
static void       group_notebook_switch_page_callback (GtkNotebook *notebook, GtkWidget*, guint page, gpointer data);
static void       table_notebook_switch_page_callback (GtkNotebook *notebook, GtkWidget*, guint page, gpointer data);
static gboolean   helper_agent_input_handler (GIOChannel *source, GIOCondition condition, gpointer user_data);
static void       slot_exit (const HelperAgent *, int ic, const String &uuid);
static void       slot_trigger_property (const HelperAgent *agent, int ic, const String &uuid, const String &property);
static void       run (const String &display);
static void       load_recently_used ();
static void       save_recently_used ();

static HelperAgent  helper_agent;
static GMainLoop   *main_loop;
static GtkWidget   *main_window;
static GtkWidget   *main_notebook;

static GtkWidget   *preview_popover;
static GtkWidget   *preview_label;
static GtkWidget   *preview_button;
static guint        preview_timeout_id;

static gint         preview_size = 80;
static gint         preview_delay = 1000;
static bool         show_preview = true;
static gint         current_group = 0;
static gint         current_table = 0;
static bool         enable_repeat = true;
static gint         repeat_delay  = 600;
static gint         repeat_frequency = 15;

static gint         main_window_xpos = 0;
static gint         main_window_ypos = 0;

static std::vector <InputGroupPointer> input_groups;

static InputTablePointer  recently_used_chars;
static InputTablePointer  recently_used_keyevents;
static GtkWidget         *recently_used_chars_vbox;
static GtkWidget         *recently_used_keyevents_vbox;

static HelperInfo  helper_info (String ("ff110940-b8f0-4062-9ff6-a84f4f3575c0"),
                                "",
                                String (SCIM_INPUT_PAD_ICON),
                                "",
                                SCIM_HELPER_STAND_ALONE);


//Module Interface
extern "C" {
    void scim_module_init (void)
    {
        bindtextdomain (GETTEXT_PACKAGE, SCIM_INPUT_PAD_LOCALEDIR);
        bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");

        helper_info.name = String (_("Input Pad"));
        helper_info.description = String (_("An On Screen Input Pad to input some symbols easily."));
    }

    void scim_module_exit (void)
    {
    }

    unsigned int scim_helper_module_number_of_helpers (void)
    {
        return 1;
    }

    bool scim_helper_module_get_helper_info (unsigned int idx, HelperInfo &info)
    {
        if (idx == 0) {
            info = helper_info; 
            return true;
        }
        return false;
    }

    void scim_helper_module_run_helper (const String &uuid, const ConfigPointer &config, const String &display)
    {
        SCIM_DEBUG_MAIN(1) << "input_pad_LTX_scim_helper_module_run_helper ()\n";

        if (uuid == "ff110940-b8f0-4062-9ff6-a84f4f3575c0") {
            show_preview  = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_SHOW_PREVIEW), (bool) show_preview);
            preview_size  = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_SIZE), (int) preview_size);
            preview_delay = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_DELAY), (int) preview_delay);
            current_group = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_GROUP), (int) current_group);
            current_table = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_TABLE), (int) current_table);
            enable_repeat = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_ENABLE_REPEAT), (bool) enable_repeat);
            repeat_delay  = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_DELAY), (int) repeat_delay);
            repeat_frequency = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_FREQUENCY), (int) repeat_frequency);
            main_window_xpos = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_XPOS), (int) main_window_xpos);
            main_window_ypos = config->read (String (SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_YPOS), (int) main_window_ypos);

            if (repeat_frequency <= 0) repeat_frequency = 1;
            else if (repeat_frequency > 100) repeat_frequency = 100;

            run (display);

            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_SHOW_PREVIEW), (bool) show_preview);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_SIZE), (int) preview_size);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_PREVIEW_DELAY), (int) preview_delay);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_GROUP), (int) current_group);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_CURRENT_TABLE), (int) current_table);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_ENABLE_REPEAT), (bool) enable_repeat);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_DELAY), (int) repeat_delay);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_REPEAT_FREQUENCY), (int) repeat_frequency);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_XPOS), (int) main_window_xpos);
            config->write (String (SCIM_CONFIG_HELPER_INPUT_PAD_MAIN_WINDOW_YPOS), (int) main_window_ypos);
        }

        SCIM_DEBUG_MAIN(1) << "exit input_pad_LTX_scim_helper_module_run_helper ()\n";
    }
}

static void
quit_main_loop ()
{
    if (main_loop)
        g_main_loop_quit (main_loop);
}

static gboolean
helper_agent_input_handler (GIOChannel * /*source*/, GIOCondition condition, gpointer user_data)
{
    if (condition == G_IO_IN) {
        HelperAgent *agent = static_cast<HelperAgent *> (user_data);
        if (agent && agent->has_pending_event ())
            agent->filter_event ();
    } else if (condition == G_IO_ERR || condition == G_IO_HUP) {
        quit_main_loop ();
    }
    return TRUE;
}

static void
slot_exit (const HelperAgent *, int /*ic*/, const String & /*uuid*/)
{
    quit_main_loop ();
}

// GTK4 can neither place a window nor keep it from taking the focus. Both
// matter for an input pad, and both work on X11 through Xlib.
#ifdef SCIM_INPUT_PAD_HAVE_X11
static GdkSurface *
x11_surface (GtkWidget *window)
{
    GdkSurface *s = gtk_native_get_surface (GTK_NATIVE (window));
    return (s && GDK_IS_X11_SURFACE (s)) ? s : 0;
}
#endif

static void
get_main_window_position ()
{
#ifdef SCIM_INPUT_PAD_HAVE_X11
    GdkSurface *s = x11_surface (main_window);
    if (s && gtk_widget_get_mapped (main_window)) {
        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        // XMoveWindow () places the window manager's frame, not the client
        // area, so save the origin of the outermost ancestor below the root.
        Display *dpy = GDK_SURFACE_XDISPLAY (s);
        Window   win = gdk_x11_surface_get_xid (s);
        Window   root, parent, *children;
        unsigned int n;
        while (XQueryTree (dpy, win, &root, &parent, &children, &n)) {
            if (children) XFree (children);
            if (parent == root || parent == None) break;
            win = parent;
        }
        Window   child;
        XTranslateCoordinates (dpy, win, DefaultRootWindow (dpy),
                               0, 0, &main_window_xpos, &main_window_ypos, &child);
        G_GNUC_END_IGNORE_DEPRECATIONS
    }
#endif
}

#ifdef SCIM_INPUT_PAD_HAVE_X11
// Ask the window manager never to focus the pad: clear the input hint and
// drop WM_TAKE_FOCUS, which GDK answers by focusing the window itself.
static void
x11_set_no_focus (Display *dpy, Window xid)
{
    XWMHints *hints = XGetWMHints (dpy, xid);
    if (!hints) hints = XAllocWMHints ();
    if (hints) {
        hints->flags |= InputHint;
        hints->input = False;
        XSetWMHints (dpy, xid, hints);
        XFree (hints);
    }

    Atom *protocols;
    int   n;
    if (XGetWMProtocols (dpy, xid, &protocols, &n)) {
        Atom take_focus = XInternAtom (dpy, "WM_TAKE_FOCUS", False);
        int  k = 0;
        for (int i = 0; i < n; ++i)
            if (protocols [i] != take_focus)
                protocols [k++] = protocols [i];
        XSetWMProtocols (dpy, xid, protocols, k);
        XFree (protocols);
    }
}

// Set when the hints of the current mapping have reached the window manager.
static bool main_window_no_focus_applied = false;
#endif

static void
main_window_realize_callback (GtkWidget *widget, gpointer /*data*/)
{
#ifdef SCIM_INPUT_PAD_HAVE_X11
    GdkSurface *s = x11_surface (widget);
    if (!s) return;

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    x11_set_no_focus (GDK_SURFACE_XDISPLAY (s), gdk_x11_surface_get_xid (s));
    G_GNUC_END_IGNORE_DEPRECATIONS
#else
    (void) widget;
#endif
}

static void
main_window_unmap_callback (GtkWidget * /*widget*/, gpointer /*data*/)
{
#ifdef SCIM_INPUT_PAD_HAVE_X11
    main_window_no_focus_applied = false;
#endif
}

static void
main_window_map_callback (GtkWidget *widget, gpointer /*data*/)
{
#ifdef SCIM_INPUT_PAD_HAVE_X11
    GdkSurface *s = x11_surface (widget);
    if (!s) return;

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    Display *dpy = GDK_SURFACE_XDISPLAY (s);
    Window   xid = gdk_x11_surface_get_xid (s);

    // GDK rewrites WM_HINTS with the input hint set every time it maps the
    // window, and window managers read the hints when they take the window
    // on. So clear the hint again and map the window once more, keeping a
    // click on the pad from taking the focus away from the client that
    // receives the symbols.
    x11_set_no_focus (dpy, xid);
    if (!main_window_no_focus_applied) {
        main_window_no_focus_applied = true;
        XWithdrawWindow (dpy, xid, DefaultScreen (dpy));
        XSync (dpy, False);
        XMapWindow (dpy, xid);
    }

    XMoveWindow (dpy, xid, main_window_xpos, main_window_ypos);
    XFlush (dpy);
    G_GNUC_END_IGNORE_DEPRECATIONS
#else
    (void) widget;
#endif
}

static void
slot_trigger_property (const HelperAgent * /*agent*/, int /*ic*/, const String & /*uuid*/, const String &property)
{
    if (property == "/InputPad" && main_window) {
        if (gtk_widget_get_visible (main_window)) {
            get_main_window_position ();
            hide_preview ();
            gtk_widget_set_visible (main_window, FALSE);
        } else {
            // Not gtk_window_present (): that activates the window.
            gtk_widget_set_visible (main_window, TRUE);
        }
    }
}

static void
send_button_content (GtkButton *button)
{
    if (helper_agent.get_connection_number () < 0) return;

    gpointer type = g_object_get_data (G_OBJECT (button), "element_type");

    if (type == GINT_TO_POINTER (INPUT_ELEMENT_STRING)) {
        const gchar *str = gtk_button_get_label(GTK_BUTTON(button));
        if (str)
            helper_agent.commit_string (-1, "", scim::utf8_mbstowcs (str));
    } else if (type == GINT_TO_POINTER (INPUT_ELEMENT_KEY)) {
        uint32 code = static_cast <uint32> (GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (button), "element_key_code")));
        uint16 mask = static_cast <uint16> (GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (button), "element_key_mask")));
        KeyEvent key (code, (mask & ~SCIM_KEY_ReleaseMask));
        KeyEvent key_release (code, mask | SCIM_KEY_ReleaseMask);
        if (!key.empty ()) {
            helper_agent.send_key_event (-1, "", key);
            helper_agent.send_key_event (-1, "", key_release);
        }
    }
}

// Drop the buttons of a table page; they are created again when the page
// is shown.
static void
reset_table_page (GtkWidget *vbox)
{
    GtkWidget *widget = (GtkWidget *) g_object_get_data (G_OBJECT (vbox), "table_root_widget");

    if (widget) {
        if (preview_button && gtk_widget_is_ancestor (preview_button, widget))
            hide_preview ();
        gtk_box_remove (GTK_BOX (vbox), widget);
    }
    g_object_set_data (G_OBJECT (vbox), "table_widget", 0);
    g_object_set_data (G_OBJECT (vbox), "table_root_widget", 0);
    g_object_set_data (G_OBJECT (vbox), "done", GINT_TO_POINTER (0));
}

static void
add_button_content_to_recently_used (GtkButton *button)
{
    InputElement elm;
    GtkWidget *vbox = 0;

    elm.type = (InputElementType) GPOINTER_TO_INT(g_object_get_data (G_OBJECT (button), "element_type"));

    if (elm.type == INPUT_ELEMENT_STRING) {
        const gchar *str = gtk_button_get_label(GTK_BUTTON(button));
        if (str) {
            elm.data = String (str);
            if (!recently_used_chars->find_element (elm)) {
                recently_used_chars->prepend_element (elm);
                if (recently_used_chars->number_of_elements () > 50)
                    recently_used_chars->drop_oldest ();
                vbox = recently_used_chars_vbox;
            }
        }
    } else if (elm.type == INPUT_ELEMENT_KEY) {
        uint32 code = static_cast <uint32> (GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (button), "element_key_code")));
        uint16 mask = static_cast <uint16> (GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (button), "element_key_mask")));
        KeyEvent key (code, (mask & ~SCIM_KEY_ReleaseMask));
        if (!key.empty ()) {
            elm.data = key.get_key_string ();
            if (!recently_used_keyevents->find_element (elm)) {
                recently_used_keyevents->prepend_element (elm);
                if (recently_used_keyevents->number_of_elements () > 20)
                    recently_used_keyevents->drop_oldest ();
                vbox = recently_used_keyevents_vbox;
            }
        }
    }

    // destroy the old table page.
    if (vbox)
        reset_table_page (vbox);
}

static void
stop_button_repeat (GtkButton *button)
{
    guint id = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (button), "button_repeat_timeout_id"));
    if (id)
        g_source_remove (id);
    g_object_set_data (G_OBJECT (button), "button_repeat_timeout_id", GUINT_TO_POINTER (0));
    g_object_set_data (G_OBJECT (button), "initial_pressed", GINT_TO_POINTER (0));
}

static void
button_pressed_callback (GtkButton *button, gpointer recently)
{
    send_button_content (button);

    if (!recently) {
        add_button_content_to_recently_used (button);
    }

    if (enable_repeat) {
        stop_button_repeat (button);
        guint id = g_timeout_add (repeat_delay, button_repeat_timeout, button);
        g_object_set_data (G_OBJECT (button), "button_repeat_timeout_id", GUINT_TO_POINTER (id));
        g_object_set_data (G_OBJECT (button), "initial_pressed", GINT_TO_POINTER (1));
    }
}

static void
button_released_callback (GtkButton *button, gpointer /*user_data*/)
{
    stop_button_repeat (button);
}

// The release may never reach the gesture: when the pad is minimised or
// hidden while a button is held, it goes to another window. Ask the pointer
// itself whether the button is still down before committing again.
static bool
button_still_held (GtkWidget *button)
{
    if (!gtk_widget_get_mapped (button))
        return false;

    GtkNative *native = gtk_widget_get_native (button);
    GdkSurface *surface = native ? gtk_native_get_surface (native) : 0;
    if (!surface || !gdk_surface_get_mapped (surface))
        return false;

    if (GDK_IS_TOPLEVEL (surface) &&
        (gdk_toplevel_get_state (GDK_TOPLEVEL (surface)) & GDK_TOPLEVEL_STATE_MINIMIZED))
        return false;

    // 0: a touch or pen press, or a button with no mask; trust "end".
    guint held = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (button), "button_held_mask"));
    if (!held)
        return true;

    GdkSeat *seat = gdk_display_get_default_seat (gdk_surface_get_display (surface));
    GdkDevice *pointer = seat ? gdk_seat_get_pointer (seat) : 0;
    if (!pointer)
        return true;

    GdkModifierType mask = (GdkModifierType) 0;
    double x, y;
    gdk_surface_get_device_position (surface, pointer, &x, &y, &mask);
    return (mask & held) != 0;
}

static gboolean
button_repeat_timeout (gpointer data)
{
    GtkButton *button = GTK_BUTTON (data);

    if (!button_still_held (GTK_WIDGET (button))) {
        // This source ends by returning FALSE; do not remove it twice.
        g_object_set_data (G_OBJECT (button), "button_repeat_timeout_id", GUINT_TO_POINTER (0));
        stop_button_repeat (button);
        gtk_widget_unset_state_flags (GTK_WIDGET (button), GTK_STATE_FLAG_ACTIVE);
        return FALSE;
    }

    send_button_content (button);

    if (g_object_get_data (G_OBJECT (button), "initial_pressed") == GINT_TO_POINTER (1)) {
        guint id = g_timeout_add (1000/repeat_frequency, button_repeat_timeout, button);
        g_object_set_data (G_OBJECT (button), "button_repeat_timeout_id", GUINT_TO_POINTER (id));
        g_object_set_data (G_OBJECT (button), "initial_pressed", GINT_TO_POINTER (0));
        return FALSE;
    }
    return TRUE;
}

// GtkButton lost its "pressed" and "released" signals in GTK4. A click
// gesture that claims the press drives the repeat instead; the button only
// gets the pressed look.
static void
button_gesture_pressed (GtkGestureClick *gesture, int /*n_press*/, double /*x*/, double /*y*/, gpointer recently)
{
    GtkWidget *button = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));

    gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);

    guint held = 0;
    switch (gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture))) {
        case 1: held = GDK_BUTTON1_MASK; break;
        case 2: held = GDK_BUTTON2_MASK; break;
        case 3: held = GDK_BUTTON3_MASK; break;
        case 4: held = GDK_BUTTON4_MASK; break;
        case 5: held = GDK_BUTTON5_MASK; break;
    }
    // Only a mouse-like device reports its buttons through the seat pointer;
    // touch and pen presses do not (notably on Wayland), so for them rely on
    // "end" and the unmap/minimize checks alone.
    GdkDevice *device = gtk_gesture_get_device (GTK_GESTURE (gesture));
    if (gtk_gesture_single_get_current_sequence (GTK_GESTURE_SINGLE (gesture)) ||
        !device ||
        (gdk_device_get_source (device) != GDK_SOURCE_MOUSE &&
         gdk_device_get_source (device) != GDK_SOURCE_TOUCHPAD &&
         gdk_device_get_source (device) != GDK_SOURCE_TRACKPOINT))
        held = 0;
    g_object_set_data (G_OBJECT (button), "button_held_mask", GUINT_TO_POINTER (held));
    gtk_widget_set_state_flags (button, GTK_STATE_FLAG_ACTIVE, FALSE);
    button_pressed_callback (GTK_BUTTON (button), recently);
}

// "end" comes on release and on cancel. "stopped" is no use here: it fires
// at the double-click timeout while the button is still held down.
static void
button_gesture_end (GtkGesture *gesture, GdkEventSequence * /*sequence*/, gpointer recently)
{
    GtkWidget *button = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));

    gtk_widget_unset_state_flags (button, GTK_STATE_FLAG_ACTIVE);
    button_released_callback (GTK_BUTTON (button), recently);
}

static void
button_unmap_callback (GtkWidget *button, gpointer /*user_data*/)
{
    gtk_widget_unset_state_flags (button, GTK_STATE_FLAG_ACTIVE);
    stop_button_repeat (GTK_BUTTON (button));
}

static gboolean
show_preview_timeout (gpointer data)
{
    GtkWidget *button = GTK_WIDGET (data);

    preview_timeout_id = 0;

    String str;
    WideString wstr;

    char buf [1024];
    const char *label = gtk_button_get_label (GTK_BUTTON (button));
    gchar *escaped = g_markup_escape_text (label ? label : "", -1);

    snprintf (buf, 1024, "<span font_desc=\"%d\">%s</span>\n", preview_size, escaped);
    g_free (escaped);

    str = String (buf);
    wstr = utf8_mbstowcs (label ? label : "");

    for (size_t i = 0; i < wstr.length (); ++i) {
        snprintf (buf, 1024, (wstr [i] > 0xFFFF) ? "U+%06X " : "U+%04X ", wstr [i]);
        str += String (buf);
    }

    gtk_label_set_markup (GTK_LABEL (preview_label), str.c_str ());

    // A popover next to the button replaces the popup window that was
    // placed at the pointer; GTK4 can not place windows.
    if (gtk_widget_get_parent (preview_popover) != button) {
        if (gtk_widget_get_parent (preview_popover))
            gtk_widget_unparent (preview_popover);
        gtk_widget_set_parent (preview_popover, button);
    }
    gtk_popover_popup (GTK_POPOVER (preview_popover));

    return FALSE;
}

static void
hide_preview ()
{
    if (preview_timeout_id) {
        g_source_remove (preview_timeout_id);
        preview_timeout_id = 0;
    }
    if (preview_popover && gtk_widget_get_parent (preview_popover)) {
        gtk_popover_popdown (GTK_POPOVER (preview_popover));
        gtk_widget_unparent (preview_popover);
    }
    preview_button = 0;
}

static void
button_enter_callback (GtkEventControllerMotion *controller, double /*x*/, double /*y*/, gpointer /*data*/)
{
    if (!show_preview) return;

    GtkWidget *button = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (controller));

    hide_preview ();
    preview_button = button;
    preview_timeout_id = g_timeout_add (preview_delay, show_preview_timeout, button);
}

static void
button_leave_callback (GtkEventControllerMotion * /*controller*/, gpointer /*data*/)
{
    hide_preview ();
}

static GtkWidget *
create_table_page (GtkWidget *table_widget, const InputTablePointer &table, size_t start, size_t n, bool recently)
{
    GtkWidget *button;

    if (table.null () || table->number_of_elements () == 0) return 0;

    if (!table_widget) {
        table_widget = gtk_grid_new ();
        gtk_grid_set_row_homogeneous (GTK_GRID (table_widget), TRUE);
        gtk_grid_set_column_homogeneous (GTK_GRID (table_widget), TRUE);
    }

    size_t i = 0;

    if (n == 0) n = table->number_of_elements ();

    for (i = start; i < table->number_of_elements () && n > 0; ++i, --n) {
        InputElement elm = table->get_element (i);

        if (elm.type == INPUT_ELEMENT_NONE) continue;

        int row = i / table->get_columns ();
        int col = i % table->get_columns ();

        button = 0;
        bool preview = false;

        if (elm.type == INPUT_ELEMENT_STRING) {
            button = gtk_button_new_with_label (elm.data.c_str ());
            g_object_set_data (G_OBJECT (button), "element_type", GINT_TO_POINTER (INPUT_ELEMENT_STRING));
            preview = true;
        } else if (elm.type == INPUT_ELEMENT_KEY) {
            KeyEvent key (elm.data);
            if (!key.empty ()) {
                String label;
                ucs4_t wc = key.get_unicode_code ();
                if (key.mask == 0 && wc > 0x20 && (key.code < 0xF000 || key.code > 0x01000000)) {
                    char mb [8];
                    mb [utf8_wctomb ((unsigned char *)mb, wc, 8)] = 0;
                    label = String (mb);
                    preview = true;
                } else {
                    label = elm.data;
                }
                button = gtk_button_new_with_label (label.c_str ());
                g_object_set_data (G_OBJECT (button), "element_type", GINT_TO_POINTER (INPUT_ELEMENT_KEY));
                g_object_set_data (G_OBJECT (button), "element_key_code", GSIZE_TO_POINTER ((gsize) key.code));
                g_object_set_data (G_OBJECT (button), "element_key_mask", GSIZE_TO_POINTER ((gsize) key.mask));
            }
        }

        if (button) {
            gtk_widget_set_focusable (button, FALSE);
            gtk_widget_set_focus_on_click (button, FALSE);

            GtkGesture *gesture = gtk_gesture_click_new ();
            gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (gesture), GTK_PHASE_CAPTURE);
            g_signal_connect (gesture, "pressed", G_CALLBACK (button_gesture_pressed), GINT_TO_POINTER (recently));
            g_signal_connect (gesture, "end", G_CALLBACK (button_gesture_end), GINT_TO_POINTER (recently));
            gtk_widget_add_controller (button, GTK_EVENT_CONTROLLER (gesture));

            // Do not leave a repeat running for a button that goes away or
            // is hidden with the pad.
            g_signal_connect (button, "unrealize", G_CALLBACK (button_released_callback), 0);
            g_signal_connect (button, "unmap", G_CALLBACK (button_unmap_callback), 0);

            if (preview) {
                GtkEventController *motion = gtk_event_controller_motion_new ();
                g_signal_connect (motion, "enter", G_CALLBACK (button_enter_callback), 0);
                g_signal_connect (motion, "leave", G_CALLBACK (button_leave_callback), 0);
                gtk_widget_add_controller (button, motion);
            }
            gtk_grid_attach (GTK_GRID (table_widget), button, col, row, 1, 1);
        }
    }

    return table_widget;
}

static void
group_notebook_switch_page_callback (GtkNotebook *notebook, GtkWidget *, guint page, gpointer /*data*/)
{
    GtkWidget *tablebook = gtk_notebook_get_nth_page (notebook, page);

    gint curtable = gtk_notebook_get_current_page (GTK_NOTEBOOK (tablebook));

    GtkWidget *vbox = gtk_notebook_get_nth_page (GTK_NOTEBOOK (tablebook), curtable);

    current_group = page;

    hide_preview ();

    if (g_object_get_data (G_OBJECT (vbox), "done") == GINT_TO_POINTER (1))
        return;

    g_idle_add (create_table_idle_func, GINT_TO_POINTER ((page << 16) | (curtable & 0xFFFF)));
}

static void
table_notebook_switch_page_callback (GtkNotebook *notebook, GtkWidget*, guint page, gpointer /*data*/)
{
    gint       grouppage = gtk_notebook_get_current_page (GTK_NOTEBOOK (main_notebook));

    GtkWidget *vbox = gtk_notebook_get_nth_page (notebook, page);

    current_table = page;

    hide_preview ();

    if (g_object_get_data (G_OBJECT (vbox), "done") == GINT_TO_POINTER (1))
        return;

    g_idle_add (create_table_idle_func, GINT_TO_POINTER ((grouppage << 16) | (page & 0xFFFF)));
}

static GtkWidget *
create_table_vbox (InputTable *table)
{
    GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
    g_object_set_data (G_OBJECT (vbox), "table_pointer", table);
    g_object_set_data (G_OBJECT (vbox), "table_widget", 0);
    return vbox;
}

static GtkWidget *
create_table_notebook ()
{
    GtkWidget *notebook = gtk_notebook_new ();
    gtk_notebook_set_scrollable (GTK_NOTEBOOK(notebook), TRUE);
    gtk_notebook_popup_enable (GTK_NOTEBOOK(notebook));
    gtk_notebook_set_show_border (GTK_NOTEBOOK(notebook), FALSE);
    return notebook;
}

static GtkWidget *
create_group_page (const InputGroupPointer &group)
{
    GtkWidget *notebook;
    GtkWidget *vbox;
  
    if (group.null () || group->number_of_tables () == 0) return 0;

    notebook = create_table_notebook ();

    for (size_t i = 0; i < group->number_of_tables (); ++i) {
        InputTablePointer table = group->get_table (i);
        if (!table.null () && table->number_of_elements () > 0) {
            vbox = create_table_vbox (table.get ());
            gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                                      vbox,
                                      gtk_label_new (_(table->get_name ().c_str ())));
        }
    }

    g_signal_connect (G_OBJECT (notebook), "switch-page", G_CALLBACK (table_notebook_switch_page_callback), 0);

    return notebook;
}

static GtkWidget *
create_recently_used_group_page ()
{
    GtkWidget *notebook;
    GtkWidget *vbox;

    notebook = create_table_notebook ();

    // Recently used chars
    vbox = create_table_vbox (recently_used_chars.get ());
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                              vbox,
                              gtk_label_new (_(recently_used_chars->get_name ().c_str ())));

    g_object_set_data (G_OBJECT (vbox), "recently", GINT_TO_POINTER (1));
    recently_used_chars_vbox = vbox;

    // Recently used KeyEvents
    vbox = create_table_vbox (recently_used_keyevents.get ());
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                              vbox,
                              gtk_label_new (_(recently_used_keyevents->get_name ().c_str ())));

    g_object_set_data (G_OBJECT (vbox), "recently", GINT_TO_POINTER (1));
    recently_used_keyevents_vbox = vbox;

    g_signal_connect (G_OBJECT (notebook), "switch-page", G_CALLBACK (table_notebook_switch_page_callback), 0);

    return notebook;
}

static GtkWidget *
create_group_notebook (const std::vector <InputGroupPointer> &groups)
{
    GtkWidget *notebook;

    if (groups.size () == 0) return 0;

    notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable (GTK_NOTEBOOK(notebook), TRUE);
    gtk_notebook_popup_enable (GTK_NOTEBOOK(notebook));

    for (size_t i = 0; i < groups.size (); ++i) {
        if (groups [i]->number_of_tables () > 0) {
            gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                                      create_group_page (groups [i]),
                                      gtk_label_new (_(groups [i]->get_name ().c_str ())));
        }
    }

    // Add recently used group page
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook),
                              create_recently_used_group_page (),
                              gtk_label_new (_("Recently Used")));

    g_signal_connect (G_OBJECT (notebook), "switch-page", G_CALLBACK (group_notebook_switch_page_callback), 0);

    return notebook;
}

static gboolean
create_table_idle_func (gpointer data)
{
    gint       grouppage = gtk_notebook_get_current_page (GTK_NOTEBOOK (main_notebook));
    GtkWidget *tablebook = gtk_notebook_get_nth_page (GTK_NOTEBOOK (main_notebook), grouppage);
    gint       tablepage = gtk_notebook_get_current_page (GTK_NOTEBOOK (tablebook));
    GtkWidget  *vbox     = gtk_notebook_get_nth_page (GTK_NOTEBOOK (tablebook), tablepage);

    if (data != GINT_TO_POINTER (grouppage << 16 | (tablepage & 0xFFFF)))
        return FALSE;

    if (g_object_get_data (G_OBJECT (vbox), "done") == GINT_TO_POINTER (1))
        return FALSE;

    gpointer recently = g_object_get_data (G_OBJECT (vbox), "recently");

    InputTable *table = static_cast <InputTable *> (g_object_get_data (G_OBJECT (vbox), "table_pointer"));
    GtkWidget  *widget = (GtkWidget *) g_object_get_data (G_OBJECT (vbox), "table_widget");

    if (!table || table->number_of_elements () == 0) return FALSE;

    size_t start = 0;
    if (widget == 0) {
        GtkWidget *scroll;
        GtkWidget *subbox;

        scroll = gtk_scrolled_window_new ();
        gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
                                        GTK_POLICY_NEVER, GTK_POLICY_ALWAYS);
        gtk_scrolled_window_set_propagate_natural_width (GTK_SCROLLED_WINDOW (scroll), TRUE);
        gtk_widget_set_vexpand (scroll, TRUE);
        gtk_box_append (GTK_BOX (vbox), scroll);

        subbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

        // The scrolled window puts the box in a viewport.
        gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scroll), subbox);

        widget = create_table_page (0, table, 0, 1, recently);
        gtk_box_append (GTK_BOX (subbox), widget);

        g_object_set_data (G_OBJECT (vbox), "table_widget", (gpointer) widget);
        g_object_set_data (G_OBJECT (vbox), "table_root_widget", (gpointer) scroll);
    } else {
        start = GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (vbox), "table_start"));
        if (start < table->number_of_elements ())
            create_table_page (widget, table, start, 1, recently);
    }

    start ++;

    if (start >= table->number_of_elements ()) {
        g_object_set_data (G_OBJECT (vbox), "done", GINT_TO_POINTER (1));
        return FALSE;
    } 

    g_object_set_data (G_OBJECT (vbox), "table_start", GSIZE_TO_POINTER (start));

    return TRUE;
}

static void
options_checkbox_toggled_callback (GtkCheckButton *checkbutton, gpointer user_data)
{
    GtkWidget *widget = GTK_WIDGET (user_data);

    gtk_widget_set_sensitive (widget, gtk_check_button_get_active (checkbutton));
}

struct OptionsDialog
{
    GtkWidget *window;
    GtkWidget *show_preview_checkbox;
    GtkWidget *enable_repeat_checkbox;
    GtkWidget *repeat_delay_spin_button;
    GtkWidget *repeat_frequency_spin_button;
    GtkWidget *preview_size_spin_button;
    GtkWidget *preview_delay_spin_button;
    GtkWidget *clear_recently_used_checkbox;
};

static GtkWidget *
options_add_check_button (GtkWidget *box, const char *label, const char *tip)
{
    GtkWidget *button = gtk_check_button_new_with_mnemonic (label);
    gtk_widget_set_tooltip_text (button, tip);
    gtk_box_append (GTK_BOX (box), button);
    return button;
}

static GtkWidget *
options_add_spin_button (GtkWidget *box, const char *label_text, const char *tip,
                         double min, double max, double step, double value)
{
    GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_append (GTK_BOX (box), hbox);

    GtkWidget *label = gtk_label_new_with_mnemonic (label_text);
    gtk_label_set_xalign (GTK_LABEL (label), 1.0);
    gtk_widget_set_hexpand (label, TRUE);
    gtk_box_append (GTK_BOX (hbox), label);

    GtkWidget *spin = gtk_spin_button_new_with_range (min, max, step);
    gtk_spin_button_set_numeric (GTK_SPIN_BUTTON (spin), TRUE);
    gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON (spin), TRUE);
    gtk_spin_button_set_digits (GTK_SPIN_BUTTON (spin), 0);
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (spin), value);
    gtk_widget_set_tooltip_text (spin, tip);
    gtk_label_set_mnemonic_widget (GTK_LABEL (label), spin);
    gtk_box_append (GTK_BOX (hbox), spin);
    return spin;
}

static void
options_dialog_ok_clicked (GtkButton * /*button*/, gpointer user_data)
{
    OptionsDialog *d = static_cast <OptionsDialog *> (user_data);

    show_preview = gtk_check_button_get_active (GTK_CHECK_BUTTON (d->show_preview_checkbox));
    preview_size = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (d->preview_size_spin_button));
    preview_delay = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (d->preview_delay_spin_button));
    enable_repeat = gtk_check_button_get_active (GTK_CHECK_BUTTON (d->enable_repeat_checkbox));
    repeat_delay = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (d->repeat_delay_spin_button));
    repeat_frequency = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (d->repeat_frequency_spin_button));

    // Clear recently used pages.
    if (gtk_check_button_get_active (GTK_CHECK_BUTTON (d->clear_recently_used_checkbox))) {
        recently_used_chars->delete_all_elements ();
        recently_used_keyevents->delete_all_elements ();

        reset_table_page (recently_used_chars_vbox);
        reset_table_page (recently_used_keyevents_vbox);
    }

    gtk_window_destroy (GTK_WINDOW (d->window));
}

static void
options_dialog_cancel_clicked (GtkButton * /*button*/, gpointer user_data)
{
    OptionsDialog *d = static_cast <OptionsDialog *> (user_data);
    gtk_window_destroy (GTK_WINDOW (d->window));
}

static void
options_button_clicked_callback (GtkButton * /*button*/, gpointer /*user_data*/)
{
    OptionsDialog *d = g_new0 (OptionsDialog, 1);
    GtkWidget *vbox;
    GtkWidget *hbox;
    GtkWidget *button;

    // GTK4 has no gtk_dialog_run (); the buttons act on their own.
    d->window = gtk_window_new ();
    gtk_window_set_title (GTK_WINDOW (d->window), _("Options"));
    gtk_window_set_modal (GTK_WINDOW (d->window), TRUE);
    gtk_window_set_transient_for (GTK_WINDOW (d->window), GTK_WINDOW (main_window));
    gtk_window_set_destroy_with_parent (GTK_WINDOW (d->window), TRUE);
    gtk_window_set_resizable (GTK_WINDOW (d->window), FALSE);
    g_object_set_data_full (G_OBJECT (d->window), "options_dialog", d, g_free);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start (vbox, 12);
    gtk_widget_set_margin_end (vbox, 12);
    gtk_widget_set_margin_top (vbox, 12);
    gtk_widget_set_margin_bottom (vbox, 12);
    gtk_window_set_child (GTK_WINDOW (d->window), vbox);

    // Show preview
    d->show_preview_checkbox = options_add_check_button (vbox, _("_Show Preview"),
                          _("Whether to show preview of a character "
                            "in a popup window with larger size."
                            "If it's enabled, then a preview window will be showed "
                            "if mouse pointer is moved onto the button and stay for "
                            "a short while."));

    // Preview size
    d->preview_size_spin_button = options_add_spin_button (vbox, _("_Preview Size (pt):"),
                          _("The size of preview, in points."),
                          10, 200, 2, preview_size);

    // Preview delay
    d->preview_delay_spin_button = options_add_spin_button (vbox, _("Preview _Delay (ms):"),
                          _("The delay between moving mouse pointer onto "
                            "the button and showing preview. In milliseconds."),
                          100, 5000, 10, preview_delay);

    gtk_box_append (GTK_BOX (vbox), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL));

    // Enable repeat
    d->enable_repeat_checkbox = options_add_check_button (vbox, _("_Enable Repeat"),
                          _("Whether to enable repeatedly committing. "
                            "If it's enabled, then the character or key event "
                            "will be committed to client repeatedly if you hold "
                            "the button pressed."));

    // Repeat delay
    d->repeat_delay_spin_button = options_add_spin_button (vbox, _("_Repeat Delay (ms):"),
                          _("The delay between pressing down the button "
                            "and starting repeatedly committing.In milliseconds."),
                          100, 1000, 10, repeat_delay);

    // Repeat frequency
    d->repeat_frequency_spin_button = options_add_spin_button (vbox, _("Repeat _Frequency (times/sec):"),
                          _("The frequency of repeatedly committing. In times/second."),
                          1, 100, 1, repeat_frequency);

    gtk_box_append (GTK_BOX (vbox), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL));

    // Clear recently used
    d->clear_recently_used_checkbox = options_add_check_button (vbox, _("_Clear Recently Used history"),
                          _("If it's checked, then the history of recently used characters and key events will be cleared."));

    gtk_check_button_set_active (GTK_CHECK_BUTTON (d->show_preview_checkbox), show_preview);
    gtk_check_button_set_active (GTK_CHECK_BUTTON (d->enable_repeat_checkbox), enable_repeat);
    gtk_widget_set_sensitive (d->preview_size_spin_button, show_preview);
    gtk_widget_set_sensitive (d->preview_delay_spin_button, show_preview);
    gtk_widget_set_sensitive (d->repeat_delay_spin_button, enable_repeat);
    gtk_widget_set_sensitive (d->repeat_frequency_spin_button, enable_repeat);

    g_signal_connect (G_OBJECT(d->show_preview_checkbox), "toggled",
                      G_CALLBACK (options_checkbox_toggled_callback),
                      d->preview_size_spin_button);
    g_signal_connect (G_OBJECT(d->show_preview_checkbox), "toggled",
                      G_CALLBACK (options_checkbox_toggled_callback),
                      d->preview_delay_spin_button);

    g_signal_connect (G_OBJECT(d->enable_repeat_checkbox), "toggled",
                      G_CALLBACK (options_checkbox_toggled_callback),
                      d->repeat_delay_spin_button);
    g_signal_connect (G_OBJECT(d->enable_repeat_checkbox), "toggled",
                      G_CALLBACK (options_checkbox_toggled_callback),
                      d->repeat_frequency_spin_button);

    // Buttons
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign (hbox, GTK_ALIGN_END);
    gtk_widget_set_margin_top (hbox, 8);
    gtk_box_append (GTK_BOX (vbox), hbox);

    button = gtk_button_new_with_mnemonic (_("_Cancel"));
    g_signal_connect (button, "clicked", G_CALLBACK (options_dialog_cancel_clicked), d);
    gtk_box_append (GTK_BOX (hbox), button);

    button = gtk_button_new_with_mnemonic (_("_OK"));
    g_signal_connect (button, "clicked", G_CALLBACK (options_dialog_ok_clicked), d);
    gtk_box_append (GTK_BOX (hbox), button);
    gtk_window_set_default_widget (GTK_WINDOW (d->window), button);

    gtk_window_present (GTK_WINDOW (d->window));
}

static gboolean
main_window_close_request_callback (GtkWindow * /*window*/, gpointer /*data*/)
{
    // The window is destroyed after this returns: save its position and
    // take the preview off its buttons while they still exist.
    get_main_window_position ();
    hide_preview ();
    return FALSE;
}

static void
main_window_destroy_callback (GtkWidget * /*widget*/, gpointer /*data*/)
{
    main_window = 0;
    quit_main_loop ();
}

static void
get_screen_size (gint &width, gint &height)
{
    // The whole desktop, not one monitor, as the GTK 2 code had it.
    GListModel *monitors = gdk_display_get_monitors (gdk_display_get_default ());
    guint n = g_list_model_get_n_items (monitors);
    GdkRectangle all = { 0, 0, 0, 0 };

    for (guint i = 0; i < n; ++i) {
        GdkMonitor *monitor = GDK_MONITOR (g_list_model_get_item (monitors, i));
        GdkRectangle geom;
        gdk_monitor_get_geometry (monitor, &geom);
        if (i == 0)
            all = geom;
        else
            gdk_rectangle_union (&all, &geom, &all);
        g_object_unref (monitor);
    }

    width = 1024;
    height = 768;

    if (n > 0 && all.width > 0 && all.height > 0) {
        width = all.x + all.width;
        height = all.y + all.height;
    }
}

static void
create_main_window ()
{
    GtkWidget *vbox;
    GtkWidget *button;

    main_window = gtk_window_new ();
    gtk_window_set_title (GTK_WINDOW (main_window), _("Input Pad"));
    g_signal_connect (G_OBJECT(main_window), "destroy", G_CALLBACK (main_window_destroy_callback), NULL);
    g_signal_connect (G_OBJECT(main_window), "close-request", G_CALLBACK (main_window_close_request_callback), NULL);
    g_signal_connect_after (G_OBJECT(main_window), "realize", G_CALLBACK (main_window_realize_callback), NULL);
    g_signal_connect_after (G_OBJECT(main_window), "map", G_CALLBACK (main_window_map_callback), NULL);
    g_signal_connect (G_OBJECT(main_window), "unmap", G_CALLBACK (main_window_unmap_callback), NULL);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    gtk_window_set_child (GTK_WINDOW (main_window), vbox);

    button = gtk_button_new_with_label (_("Options"));
    g_signal_connect (G_OBJECT (button), "clicked", G_CALLBACK (options_button_clicked_callback), 0);
    gtk_widget_set_focus_on_click (button, FALSE);
    gtk_widget_set_margin_top (button, 4);
    gtk_box_append (GTK_BOX (vbox), button);
    gtk_widget_set_tooltip_text(button, _("Open the options dialog."));

    gtk_box_append (GTK_BOX (vbox), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL));

    main_notebook = create_group_notebook (input_groups);
    gtk_widget_set_vexpand (main_notebook, TRUE);
    gtk_box_append (GTK_BOX (vbox), main_notebook);

    if (current_group < 0 || current_group >= gtk_notebook_get_n_pages (GTK_NOTEBOOK (main_notebook)))
        current_group = 0;

    GtkWidget *tablebook = gtk_notebook_get_nth_page (GTK_NOTEBOOK (main_notebook), current_group);

    if (current_table < 0 || current_table >= gtk_notebook_get_n_pages (GTK_NOTEBOOK (tablebook)))
        current_table = 0;

    gtk_notebook_set_current_page (GTK_NOTEBOOK (main_notebook),  current_group);
    gtk_notebook_set_current_page (GTK_NOTEBOOK (tablebook), current_table);

    table_notebook_switch_page_callback (GTK_NOTEBOOK (tablebook), 0, current_table, 0);

    preview_popover = gtk_popover_new ();
    g_object_ref_sink (preview_popover);
    gtk_popover_set_autohide (GTK_POPOVER (preview_popover), FALSE);
    gtk_widget_set_can_target (preview_popover, FALSE);
    preview_label  = gtk_label_new (0);
    gtk_label_set_justify (GTK_LABEL (preview_label), GTK_JUSTIFY_CENTER);
    gtk_popover_set_child (GTK_POPOVER (preview_popover), preview_label);

    gint scrw, scrh;
    get_screen_size (scrw, scrh);

    gtk_window_set_default_size (GTK_WINDOW (main_window), -1, scrh / 2);

    GtkRequisition requisition;
    gtk_widget_get_preferred_size (main_window, 0, &requisition);

    if (main_window_xpos < 0)
        main_window_xpos  =0;
    else  if(main_window_xpos > scrw - requisition.width)
        main_window_xpos = scrw - requisition.width;
                    
    if (main_window_ypos < 0)
        main_window_ypos  =0;
    else  if(main_window_ypos > scrh - scrh / 2)
        main_window_ypos = scrh - scrh / 2;

    gtk_widget_set_visible (main_window, TRUE);
}

static void
load_recently_used ()
{
    // Fall back to where older versions kept the history.
    const String dirs [] = { scim_get_user_state_dir (),
                             scim_get_home_dir () + String ("/.scim") };
    String fn;
    for (const String &dir : dirs) {
        fn = dir + String (SCIM_RECENTLY_USED_PAD_FILE);
        if (access (fn.c_str (), R_OK) == 0)
            break;
    }

    std::vector <InputGroupPointer> groups;

    if (load_input_group_file (fn, groups) > 0 &&
        groups [0]->get_name () == "Recently Used" &&
        groups [0]->number_of_tables () > 0) {
        InputTablePointer tb;
        for (size_t i = 0; i < groups [0]->number_of_tables (); ++i) {
            tb = groups [0]->get_table (i); 
            if (tb->get_name () == N_("Characters"))
                recently_used_chars = tb;
            else if (tb->get_name () == N_("KeyEvents"))
                recently_used_keyevents = tb;
        }
    }

    if (recently_used_chars.null ())
        recently_used_chars = new InputTable ("Characters", 5);
    if (recently_used_keyevents.null ())
        recently_used_keyevents = new InputTable ("KeyEvents", 1);
}

static void
save_recently_used ()
{
    String fn = scim_get_user_state_dir () + String (SCIM_RECENTLY_USED_PAD_FILE);

    InputGroupPointer grp = new InputGroup ("Recently Used");

    grp->append_table (recently_used_chars);
    grp->append_table (recently_used_keyevents);

    std::vector <InputGroupPointer> groups;

    groups.push_back (grp);

    save_input_group_file (fn, groups);
}

void run (const String &display)
{
    if (load_all_input_group_files (input_groups) == 0) return;

    if (!display.empty ())
        setenv ("DISPLAY", display.c_str (), 1);

    if (!gtk_init_check ())
        return;

    main_loop = g_main_loop_new (NULL, FALSE);

    load_recently_used ();

    create_main_window ();

    helper_agent.signal_connect_exit (slot (slot_exit));
    helper_agent.signal_connect_trigger_property (slot (slot_trigger_property));

    int fd = helper_agent.open_connection (helper_info);
    GIOChannel *ch = fd >= 0 ? g_io_channel_unix_new (fd) : 0;

    if (ch) {
        Property prop ("/InputPad", _("Input Pad"), SCIM_INPUT_PAD_ICON, _("Show/Hide Input Pad."));
        PropertyList props;

        props.push_back (prop);

        helper_agent.register_properties (props);

        g_io_add_watch (ch, G_IO_IN,  helper_agent_input_handler, (gpointer) &helper_agent);
        g_io_add_watch (ch, G_IO_ERR, helper_agent_input_handler, (gpointer) &helper_agent);
        g_io_add_watch (ch, G_IO_HUP, helper_agent_input_handler, (gpointer) &helper_agent);
    }

    g_main_loop_run (main_loop);

    save_recently_used ();

    helper_agent.close_connection ();
    if (ch)
        g_io_channel_unref (ch);

    hide_preview ();
    if (main_window) {
        // Exiting through slot_exit leaves the pad on screen.
        get_main_window_position ();
        g_signal_handlers_disconnect_by_func (main_window, (gpointer) main_window_destroy_callback, NULL);
        gtk_window_destroy (GTK_WINDOW (main_window));
        main_window = 0;
    }
    g_clear_object (&preview_popover);

    g_main_loop_unref (main_loop);
    main_loop = 0;
}

/*
vi:ts=4:nowrap:ai:expandtab
*/
