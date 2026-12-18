package plugins.quorum.Libraries.Culture.Support;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * The Java side of Libraries.Culture.Support.CultureSettings: asks
 * the computer for the person's languages, most preferred first.
 *
 * Java's own Locale can't be used alone: on the Mac it reads only the first
 * preferred language and ignores the Region setting, on Windows it reads one
 * language rather than the ordered list, and on Linux it ignores LANGUAGE.
 * So each platform asks its own way:
 *
 * - Mac: CFLocaleCopyPreferredLanguages, through Mac.so
 *   (quorum-natives/src/mac/LanguageSettingsMac.c).
 * - Windows: GetUserPreferredUILanguages, through Windows.dll
 *   (quorum-natives/src/windows/LanguageSettingsWindows.cpp).
 * - Linux: the LANGUAGE, LC_ALL, LC_MESSAGES and LANG settings, read the way
 *   the C library's gettext reads them.
 * - Android: LocaleList.
 * - iOS: NSLocale's preferred languages.
 *
 * When none of these can be read, Java's own Locale is used.
 */
public class CultureSettings {
    public java.lang.Object me_ = null;

    // Must match LANGUAGE_TAG_SEPARATOR in CultureSettings.quorum.
    static final String LANGUAGE_TAG_SEPARATOR = ",";

    // The separator inside the LANGUAGE setting on Linux.
    private static final String LINUX_LANGUAGE_SEPARATOR = ":";

    // The Linux settings, in the order the C library's gettext reads them.
    private static final String LINUX_LANGUAGE_LIST = "LANGUAGE";
    private static final String[] LINUX_LOCALE_SETTINGS = {"LC_ALL", "LC_MESSAGES", "LANG"};

    // Linux locale names that mean "no language": programs use their
    // untranslated text, and the C library then ignores LANGUAGE.
    private static final String LINUX_PLAIN_LOCALE = "C";
    private static final String LINUX_PORTABLE_LOCALE = "POSIX";

    // Java's tag for a locale with no language.
    private static final String UNDETERMINED_LANGUAGE = "und";

    public String GetPreferredLanguageTags() {
        String tags = null;
        try {
            if (IsAndroid()) {
                tags = AndroidLanguageSettings.GetPreferredLanguageTags();
            } else if (IsMac() || IsWindows()) {
                if (NativeLanguageSettings.Load()) {
                    tags = NativeLanguageSettings.GetPreferredLanguageTags();
                }
            } else if (IsLinux()) {
                tags = GetLinuxLanguageTags();
            } else {
                tags = IOSLanguageSettings.GetPreferredLanguageTags();
            }
        } catch (Throwable problem) {
            // An older native library without the function, or a platform
            // class that isn't there: Java's own Locale is used instead.
            tags = null;
        }
        if (tags == null || tags.isEmpty()) {
            tags = GetJavaLanguageTag();
        }
        return tags;
    }

    private static String GetJavaLanguageTag() {
        String tag = Locale.getDefault().toLanguageTag();
        if (tag == null || tag.equals(UNDETERMINED_LANGUAGE)) {
            return "";
        }
        return tag;
    }

    /*
     * gettext reads LANGUAGE (a list such as fr_CA:fr:en) only when the
     * locale isn't C or POSIX. The locale comes from the first of LC_ALL,
     * LC_MESSAGES and LANG that is set. The locale itself is added last, so
     * it is still used when LANGUAGE isn't set.
     */
    private static String GetLinuxLanguageTags() {
        String locale = null;
        for (int i = 0; i < LINUX_LOCALE_SETTINGS.length && locale == null; i++) {
            String value = System.getenv(LINUX_LOCALE_SETTINGS[i]);
            if (value != null && !value.isEmpty()) {
                locale = value;
            }
        }

        if (locale == null || IsPlainLocale(locale)) {
            return "";
        }

        List<String> tags = new ArrayList<String>();
        String list = System.getenv(LINUX_LANGUAGE_LIST);
        if (list != null) {
            String[] names = list.split(LINUX_LANGUAGE_SEPARATOR);
            for (int i = 0; i < names.length; i++) {
                if (!names[i].isEmpty() && !IsPlainLocale(names[i])) {
                    tags.add(names[i]);
                }
            }
        }
        tags.add(locale);
        return Join(tags);
    }

    private static boolean IsPlainLocale(String name) {
        String language = name;
        int dot = language.indexOf('.');
        if (dot >= 0) {
            language = language.substring(0, dot);
        }
        return language.equals(LINUX_PLAIN_LOCALE) || language.equals(LINUX_PORTABLE_LOCALE);
    }

    static String Join(List<String> tags) {
        StringBuilder joined = new StringBuilder();
        for (int i = 0; i < tags.size(); i++) {
            if (i > 0) {
                joined.append(LANGUAGE_TAG_SEPARATOR);
            }
            joined.append(tags.get(i));
        }
        return joined.toString();
    }

    private static String OperatingSystem() {
        return System.getProperty("os.name", "");
    }

    static boolean IsMac() {
        return OperatingSystem().contains("Mac OS X");
    }

    static boolean IsWindows() {
        return OperatingSystem().contains("Windows");
    }

    private static boolean IsAndroid() {
        String runtime = System.getProperty("java.runtime.name", "");
        return OperatingSystem().contains("Linux") && runtime.contains("Android Runtime");
    }

    private static boolean IsLinux() {
        return OperatingSystem().contains("Linux");
    }
}
