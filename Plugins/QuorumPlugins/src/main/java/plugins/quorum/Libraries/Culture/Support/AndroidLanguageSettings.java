package plugins.quorum.Libraries.Culture.Support;

import android.os.LocaleList;

/**
 * The person's languages on Android, from the system's language list
 * (Settings, System, Languages). Kept apart so that other platforms never
 * load Android's classes.
 */
final class AndroidLanguageSettings {
    private AndroidLanguageSettings() {
    }

    static String GetPreferredLanguageTags() {
        // toLanguageTags joins the tags with commas, the same separator
        // CultureSettings uses.
        return LocaleList.getDefault().toLanguageTags();
    }
}
