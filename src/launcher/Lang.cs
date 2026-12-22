// The language of the launcher and of the mod: Russian or English. One setting for both, in the
// mod's own file corruption\scripts\EawAccess\language.txt ("ru", "en" or "auto"; no file = auto).
// Auto is Russian on a Russian Windows, else English (the mod also looks at the game's text).
using System.Globalization;

namespace EawLauncher;

public static class Lang {
    public static bool Russian = true;
    public static string Choice = "auto";

    // the launcher's settings, Workshop cache and log (EAWLAUNCHER_DATA: tests only)
    public static readonly string DataDir = Environment.GetEnvironmentVariable("EAWLAUNCHER_DATA") ??
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "EawAccessLauncher");

    static string FileOf(string gameDir) => Path.Combine(gameDir, "scripts", "EawAccess", "language.txt");

    public static void Load(string gameDir) {
        Choice = "auto";
        try {
            var t = gameDir == "" ? "" : File.ReadAllText(FileOf(gameDir)).Trim().ToLowerInvariant();
            if (t.StartsWith("ru")) Choice = "ru";
            if (t.StartsWith("en")) Choice = "en";
        } catch { }
        Russian = Choice == "ru" || (Choice == "auto" && CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "ru");
        // dates and numbers in the language of the phrases
        CultureInfo.CurrentCulture = CultureInfo.DefaultThreadCurrentCulture =
            CultureInfo.GetCultureInfo(Russian ? "ru-RU" : "en-GB");
    }

    public static bool Save(string gameDir, string choice) {
        try {
            var f = FileOf(gameDir);
            if (!Directory.Exists(Path.GetDirectoryName(f))) return false;  // the mod is not installed
            File.WriteAllText(f, choice);
            Choice = choice;
            return true;
        } catch { return false; }
    }
}
