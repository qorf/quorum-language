/*
    The JavaScript side of Libraries.Culture.Support.CultureSettings.
    In a browser, the person's languages are navigator.languages, most
    preferred first. Node.js has navigator.language (version 21 and later)
    or the LANGUAGE and LANG settings; anything else reads as no setting.
*/
function plugins_quorum_Libraries_Culture_Support_CultureSettings_() {
    // Must match LANGUAGE_TAG_SEPARATOR in CultureSettings.quorum.
    var LANGUAGE_TAG_SEPARATOR = ",";
    var LINUX_LANGUAGE_SEPARATOR = ":";

    this.GetPreferredLanguageTags = function () {
        if (typeof navigator !== "undefined") {
            if (navigator.languages && navigator.languages.length > 0) {
                return navigator.languages.join(LANGUAGE_TAG_SEPARATOR);
            }
            if (navigator.language) {
                return navigator.language;
            }
        }
        if (typeof process !== "undefined" && process.env) {
            var tags = [];
            if (process.env.LANGUAGE) {
                tags = process.env.LANGUAGE.split(LINUX_LANGUAGE_SEPARATOR);
            }
            var locale = process.env.LC_ALL || process.env.LC_MESSAGES || process.env.LANG;
            if (locale) {
                tags.push(locale);
            }
            return tags.join(LANGUAGE_TAG_SEPARATOR);
        }
        return "";
    };
}
