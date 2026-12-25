# Process this file with autoconf to produce a configure script.
AC_PREREQ([2.69])
AC_INIT([scim-input-pad], [0.1.3.1], [https://github.com/scim-im/scim-input-pad/issues])
AC_CONFIG_SRCDIR([src/scim_input_pad.cpp])
AC_CONFIG_HEADERS([config.h])
AC_CONFIG_AUX_DIR([build-aux])
AC_CONFIG_MACRO_DIR([m4])

AM_INIT_AUTOMAKE([foreign])

AM_GNU_GETTEXT_VERSION([0.21])
AM_GNU_GETTEXT([external])

GETTEXT_PACKAGE=scim-input-pad
AC_SUBST(GETTEXT_PACKAGE)
AC_DEFINE_UNQUOTED(GETTEXT_PACKAGE,"$GETTEXT_PACKAGE", [The gettext domain])

LT_INIT([dlopen disable-static])

# Checks for programs.
AC_PROG_CXX
AC_PROG_CC
AC_PROG_SED
AC_LANG([C++])

AC_CHECK_HEADERS([libintl.h dirent.h])

SCIM_VERSION=1.5.0
AC_SUBST(SCIM_VERSION)

PKG_CHECK_MODULES(SCIM, [scim >= $SCIM_VERSION])
GTK_VERSION=4.10
AC_SUBST(GTK_VERSION)
PKG_CHECK_MODULES(GTK, [gtk4 >= $GTK_VERSION])

# GTK4 can neither place a window nor keep it from taking the focus; both
# work on X11 only, through Xlib.
AC_ARG_WITH([x11],
    AS_HELP_STRING([--without-x11], [do not place the input pad window on X11]),
    [], [with_x11=auto])
SCIM_INPUT_PAD_HAVE_X11=no
if test "x$with_x11" != "xno"; then
  PKG_CHECK_MODULES(X11, [gtk4-x11 x11],
                    [SCIM_INPUT_PAD_HAVE_X11=yes],
                    [SCIM_INPUT_PAD_HAVE_X11=no])
  if test "x$with_x11" = "xyes" && test "x$SCIM_INPUT_PAD_HAVE_X11" = "xno"; then
    AC_MSG_ERROR([gtk4-x11 and x11 are required for --with-x11])
  fi
fi
if test "x$SCIM_INPUT_PAD_HAVE_X11" = "xyes"; then
  AC_DEFINE(SCIM_INPUT_PAD_HAVE_X11, 1, [Define to 1 to place the input pad window on X11.])
fi

# libtool option to control which symbols are exported
# right now, symbols starting with _ are not exported
LIBTOOL_EXPORT_OPTIONS='-export-symbols-regex "^[[^_]].*"'
AC_SUBST(LIBTOOL_EXPORT_OPTIONS)

# Extra args.
AC_ARG_ENABLE(debug,
    AS_HELP_STRING([--enable-debug], [turn on debugging]),
    [], [enable_debug=no])
if test "x$enable_debug" = "xyes"; then
  AC_DEFINE(ENABLE_DEBUG,1,[Define this to enable the debug facility in libscim])
  CFLAGS="$CFLAGS -g"
  CXXFLAGS="$CXXFLAGS -g"
fi

SCIM_ICONDIR=`$PKG_CONFIG --variable=icondir scim`
SCIM_MODULEDIR=`$PKG_CONFIG --variable=moduledir scim`
SCIM_DATADIR=`$PKG_CONFIG --variable=scimdatadir scim`
SCIM_LIBDIR=`$PKG_CONFIG --variable=libdir scim`

if test "x$SCIM_ICONDIR" = "x"; then
  SCIM_ICONDIR=${datadir}/scim/icons
fi

if test "x$SCIM_MODULEDIR" = "x"; then
  SCIM_MODULEDIR=${libdir}/scim-1.0
fi

if test "x$SCIM_DATADIR" = "x"; then
  SCIM_DATADIR=${datadir}/scim
fi

if test "x$SCIM_LIBDIR" = "x"; then
  SCIM_LIBDIR=${libdir}
fi

# scim-helper-launcher lives in scim's libexecdir, not in the module dir.
SCIM_LIBEXECDIR=$SCIM_LIBDIR/scim-1.0

AC_SUBST(SCIM_ICONDIR)
AC_SUBST(SCIM_MODULEDIR)
AC_SUBST(SCIM_DATADIR)
AC_SUBST(SCIM_LIBEXECDIR)

SCIM_INPUT_PAD_DATADIR=$SCIM_DATADIR/input-pad
# Relative to scim_get_user_data_dir ().
SCIM_INPUT_PAD_USER_DATADIR=/input-pad

AC_SUBST(SCIM_INPUT_PAD_DATADIR)
AC_SUBST(SCIM_INPUT_PAD_USER_DATADIR)

AC_CONFIG_FILES([
Makefile
po/Makefile.in
data/Makefile
src/Makefile
scim-input-pad.spec
])
AC_CONFIG_FILES([data/scim-input-pad], [chmod +x data/scim-input-pad])

AC_OUTPUT
