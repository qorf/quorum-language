package plugins.quorum.Libraries.Culture.Support;

import java.util.List;
import org.robovm.apple.foundation.NSLocale;

/**
 * The person's languages on iPhone and iPad, from Settings, General,
 * Language and Region. Kept apart so that other platforms never load
 * RoboVM's classes.
 */
final class IOSLanguageSettings {
    private IOSLanguageSettings() {
    }

    static String GetPreferredLanguageTags() {
        List<String> languages = NSLocale.getPreferredLanguages();
        if (languages == null) {
            return "";
        }
        return CultureSettings.Join(languages);
    }
}
