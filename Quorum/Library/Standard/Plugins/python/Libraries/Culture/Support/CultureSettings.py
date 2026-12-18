try:
	import os
except ImportError:
	os = None

# The Python side of Libraries.Culture.Support.CultureSettings. The
# person's languages come from the LANGUAGE, LC_ALL, LC_MESSAGES and LANG
# settings, read the way the C library's gettext reads them: LANGUAGE (a list
# such as fr_CA:fr:en) counts only when the locale isn't C or POSIX.
# MicroPython has no settings to read, so it gives an empty text.

# Must match LANGUAGE_TAG_SEPARATOR in CultureSettings.quorum.
_CultureSettings_Separator = ","
_CultureSettings_Linux_Separator = ":"
_CultureSettings_Plain_Locales = ["C", "POSIX"]

def _CultureSettings_Setting(name):
	if os is None or not hasattr(os, "environ"):
		return None
	value = os.environ.get(name)
	if value is None or value == "":
		return None
	return value

def _CultureSettings_Is_Plain(name):
	return name.split(".")[0] in _CultureSettings_Plain_Locales

class plugins_quorum_Libraries_Culture_Support_CultureSettings_():
	def GetPreferredLanguageTags(self):
		locale = None
		for name in ["LC_ALL", "LC_MESSAGES", "LANG"]:
			if locale is None:
				locale = _CultureSettings_Setting(name)
		if locale is None or _CultureSettings_Is_Plain(locale):
			return ""
		tags = []
		languages = _CultureSettings_Setting("LANGUAGE")
		if languages is not None:
			for name in languages.split(_CultureSettings_Linux_Separator):
				if name != "" and not _CultureSettings_Is_Plain(name):
					tags.append(name)
		tags.append(locale)
		return _CultureSettings_Separator.join(tags)
