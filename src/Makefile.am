AM_CPPFLAGS		= -I$(top_builddir) \
			  -I$(top_srcdir) \
			  -I$(top_srcdir)/src \
			  -DSCIM_ICONDIR=\"@SCIM_ICONDIR@\" \
			  -DSCIM_INPUT_PAD_LOCALEDIR=\"$(datadir)/locale\" \
			  -DSCIM_INPUT_PAD_DATADIR=\"@SCIM_INPUT_PAD_DATADIR@\" \
			  -DSCIM_INPUT_PAD_USER_DATADIR=\"@SCIM_INPUT_PAD_USER_DATADIR@\"

noinst_HEADERS		= scim_input_group.h

# The pad file parser; nothing else links to it, so it is not installed.
noinst_LTLIBRARIES	= libscim-input-pad.la
libscim_input_pad_la_SOURCES = scim_input_group.cpp
libscim_input_pad_la_CXXFLAGS = @SCIM_CFLAGS@
libscim_input_pad_la_LIBADD = @SCIM_LIBS@ @LTLIBINTL@

moduledir		= @SCIM_MODULEDIR@/Helper
module_LTLIBRARIES	= input-pad.la
input_pad_la_SOURCES	= scim_input_pad.cpp
input_pad_la_CXXFLAGS	= @GTK_CFLAGS@ @X11_CFLAGS@ @SCIM_CFLAGS@
input_pad_la_LDFLAGS	= -avoid-version -module @LIBTOOL_EXPORT_OPTIONS@
input_pad_la_LIBADD	= libscim-input-pad.la @GTK_LIBS@ @X11_LIBS@ @SCIM_LIBS@ @LTLIBINTL@

# SCIM loads modules with dlopen(3); the libtool archives are not needed.
install-data-hook:
	rm -f $(DESTDIR)$(moduledir)/input-pad.la

uninstall-hook:
	rm -f $(DESTDIR)$(moduledir)/input-pad.so
