using System.Globalization;

namespace Metro360Studio.Services;

public enum AppLang
{
    Ru,
    En,
}

public static class Loc
{
    public static AppLang Current { get; set; } =
        CultureInfo.CurrentUICulture.TwoLetterISOLanguageName.Equals("ru", System.StringComparison.OrdinalIgnoreCase)
            ? AppLang.Ru
            : AppLang.En;

    public static bool IsRu => Current == AppLang.Ru;

    public static string T(string ru, string en) => IsRu ? ru : en;

    public static string T(string ru, string en, AppLang lang) => lang == AppLang.Ru ? ru : en;
}
