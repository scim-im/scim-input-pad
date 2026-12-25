SUBDIRS = po src data

ACLOCAL_AMFLAGS = -I m4

EXTRA_DIST = autogen.sh ChangeLog.old developers svn2cl.sh svn2cl.xsl \
             scim-input-pad.spec

.PHONY: update-ChangeLog

update-ChangeLog:
	/bin/sh $(top_srcdir)/svn2cl.sh --authors=$(top_srcdir)/developers -f $(top_srcdir)/ChangeLog
