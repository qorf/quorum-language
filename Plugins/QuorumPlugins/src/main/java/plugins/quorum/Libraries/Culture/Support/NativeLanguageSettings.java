package plugins.quorum.Libraries.Culture.Support;

import java.io.File;
import java.net.URI;

/**
 * The person's languages on the Mac and Windows, from Quorum's native
 * library: quorum-natives/src/mac/LanguageSettingsMac.c in Mac.so, and
 * quorum-natives/src/windows/LanguageSettingsWindows.cpp in Windows.dll.
 *
 * A Game loads the native library when it starts, but a program that only
 * asks for its culture may not be a Game, so the library is loaded here too.
 * It is found the same way Game does: in the jni folder beside the jar that
 * holds Quorum's plugins. Loading it a second time does nothing.
 */
final class NativeLanguageSettings {
    private static final String NATIVE_FOLDER = "jni";
    private static final String MAC_LIBRARY = "Mac.so";
    private static final String WINDOWS_LIBRARY = "Windows.dll";
    private static final String WINDOWS_NETWORK_PREFIX = "\\\\";

    private static final Object loadLock = new Object();
    private static Boolean loaded = null; // guarded by loadLock

    private NativeLanguageSettings() {
    }

    /**
     * Loads the native library, once. Returns false when it can't be found
     * or loaded.
     */
    static boolean Load() {
        synchronized (loadLock) {
            if (loaded != null) {
                return loaded.booleanValue();
            }
            loaded = Boolean.FALSE;
            try {
                URI location = NativeLanguageSettings.class.getProtectionDomain().getCodeSource().getLocation().toURI();
                String path = location.getPath();
                if (location.getAuthority() != null) {
                    path = WINDOWS_NETWORK_PREFIX + location.getAuthority() + path;
                }
                File runFolder = new File(path).getParentFile();
                String name = CultureSettings.IsWindows() ? WINDOWS_LIBRARY : MAC_LIBRARY;
                File library = new File(new File(runFolder, NATIVE_FOLDER), name);
                if (library.isFile()) {
                    System.load(library.getAbsolutePath());
                    loaded = Boolean.TRUE;
                }
            } catch (Throwable problem) {
                loaded = Boolean.FALSE;
            }
            return loaded.booleanValue();
        }
    }

    /**
     * Returns the person's languages, most preferred first, as language tags
     * joined by CultureSettings.LANGUAGE_TAG_SEPARATOR, or an empty
     * string when none can be read.
     */
    static native String GetPreferredLanguageTags();
}
