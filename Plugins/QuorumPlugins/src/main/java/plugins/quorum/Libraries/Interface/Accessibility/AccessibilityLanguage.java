package plugins.quorum.Libraries.Interface.Accessibility;

import java.util.logging.Level;
import java.util.logging.Logger;
import quorum.Libraries.Interface.Item_;

/*
    Reads the language an item's text is in (Item:GetAccessibilityLanguage)
    for the screen reader plugins, so a failure costs only the language.

    The language is one detail among many that the plugins give a screen
    reader. If reading it fails, such as when a program's own classes were
    compiled against a standard library older than these plugins and so
    don't have GetAccessibilityLanguage, the item is still given its name,
    role and everything else, with no language: the screen reader then uses
    the person's own. The failure is logged once.
*/
public final class AccessibilityLanguage {
    private static boolean warned = false;

    private AccessibilityLanguage() {
    }

    /*
        The item's language as a standard tag, such as fr-CA, or an empty
        string when nothing says or it can't be read.
    */
    public static String Get(Item_ item) {
        if (item == null) {
            return "";
        }
        try {
            String language = item.GetAccessibilityLanguage();
            return language == null ? "" : language;
        } catch (RuntimeException | LinkageError error) {
            Warn(item, error);
            return "";
        }
    }

    private static synchronized void Warn(Item_ item, Throwable error) {
        if (warned) {
            return;
        }
        warned = true;
        String advice = error instanceof LinkageError
            ? " The program was compiled against an older standard library; rebuild it with Clean and Build."
            : "";
        Logger.getLogger(AccessibilityLanguage.class.getName()).log(Level.WARNING,
            "Reading the language of " + item.getClass().getName() + " failed, so screen readers get no language."
            + advice + " Later failures are not logged.", error);
    }
}
