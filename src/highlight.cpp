#include "highlight.h"

#include <initializer_list>

using simpletext::Language;

namespace {

// What a piece of text is. Each lexer's numbered styles map onto these.
enum Kind { kComment, kNumber, kString, kKeyword, kType, kMeta, kVariable, kHeading, kError, kKinds };

struct Theme {
    const char* text;
    const char* background;
    const char* margin;
    const char* marginText;
    const char* selection;
    const char* kind[kKinds];
};

constexpr Theme kLight = {"#1F1F1F", "#FFFFFF", "#F2F2F2", "#6E6E6E", "#ADD6FF",
                          {"#008000", "#098658", "#A31515", "#0000FF", "#267F99", "#AF00DB",
                           "#001080", "#800000", "#CD3131"}};
constexpr Theme kDark = {"#D4D4D4", "#1E1E1E", "#252526", "#858585", "#264F78",
                         {"#6A9955", "#B5CEA8", "#CE9178", "#569CD6", "#4EC9B0", "#C586C0",
                          "#9CDCFE", "#DCDCAA", "#F44747"}};

struct Styles {
    Kind kind;
    std::initializer_list<int> numbers;
};

void Color(wxStyledTextCtrl& editor, const Theme& theme, std::initializer_list<Styles> styles) {
    for (const Styles& group : styles) {
        for (const int number : group.numbers) {
            editor.StyleSetForeground(number, wxColour(theme.kind[group.kind]));
        }
    }
}

constexpr const char* kCWords =
    "auto break case char const continue default do double else enum extern float for goto if "
    "inline int long register restrict return short signed sizeof static struct switch typedef "
    "union unsigned void volatile while _Bool NULL true false";
constexpr const char* kCppWords =
    "alignas alignof auto bool break case catch char char16_t char32_t class co_await co_return "
    "co_yield concept const consteval constexpr constinit const_cast continue decltype default "
    "delete do double dynamic_cast else enum explicit export extern false final float for friend "
    "goto if inline int long mutable namespace new noexcept nullptr operator override private "
    "protected public register reinterpret_cast requires return short signed sizeof static "
    "static_assert static_cast struct switch template this thread_local throw true try typedef "
    "typeid typename union unsigned using virtual void volatile wchar_t while";
constexpr const char* kCSharpWords =
    "abstract as async await base bool break byte case catch char checked class const continue "
    "decimal default delegate do double else enum event explicit extern false finally fixed float "
    "for foreach goto if implicit in int interface internal is lock long namespace new null object "
    "operator out override params private protected public readonly record ref return sbyte sealed "
    "short sizeof stackalloc static string struct switch this throw true try typeof uint ulong "
    "unchecked unsafe ushort using var virtual void volatile while yield";
constexpr const char* kJavaWords =
    "abstract assert boolean break byte case catch char class const continue default do double "
    "else enum extends false final finally float for goto if implements import instanceof int "
    "interface long native new null package private protected public record return short static "
    "strictfp super switch synchronized this throw throws transient true try var void volatile "
    "while yield";
constexpr const char* kJavaScriptWords =
    "as async await break case catch class const continue debugger default delete do else export "
    "extends false finally for from function get if import in instanceof let new null of return "
    "set static super switch this throw true try typeof undefined var void while with yield";
constexpr const char* kTypeScriptWords =
    "abstract any as asserts async await bigint boolean break case catch class const continue "
    "debugger declare default delete do else enum export extends false finally for from function "
    "get if implements import in infer instanceof interface is keyof let module namespace never "
    "new null number object of private protected public readonly return satisfies set static "
    "string super switch symbol this throw true try type typeof undefined unique unknown var void "
    "while with yield";
constexpr const char* kGoWords =
    "break case chan const continue default defer else fallthrough for func go goto if import "
    "interface map package range return select struct switch type var true false nil iota";
constexpr const char* kGoTypes =
    "any bool byte comparable complex64 complex128 error float32 float64 int int8 int16 int32 "
    "int64 rune string uint uint8 uint16 uint32 uint64 uintptr";
constexpr const char* kSwiftWords =
    "actor any as associatedtype async await break case catch class continue default defer deinit "
    "do else enum extension fallthrough false fileprivate final for func guard if import in init "
    "inout internal is lazy let mutating nil open operator override private protocol public "
    "repeat rethrows return self Self some static struct subscript super switch throw throws true "
    "try typealias var weak where while";
constexpr const char* kPythonWords =
    "False None True and as assert async await break class continue def del elif else except "
    "finally for from global if import in is lambda nonlocal not or pass raise return try while "
    "with yield";
constexpr const char* kRustWords =
    "as async await break const continue crate dyn else enum extern false fn for if impl in let "
    "loop match mod move mut pub ref return self Self static struct super trait true type unsafe "
    "use where while";
constexpr const char* kRustTypes =
    "bool char f32 f64 i8 i16 i32 i64 i128 isize str u8 u16 u32 u64 u128 usize String Vec Option "
    "Result Box";
constexpr const char* kRubyWords =
    "BEGIN END alias and begin break case class def defined? do else elsif end ensure false for "
    "if in module next nil not or redo rescue retry return self super then true undef unless "
    "until when while yield";
constexpr const char* kShellWords =
    "break case continue do done elif else esac eval exec exit export fi for function if in "
    "local readonly return set shift then trap unset until while";
constexpr const char* kSqlWords =
    "add all alter and as asc begin between by cascade case check column commit constraint create "
    "cross database default delete desc distinct drop else end exists foreign from full group "
    "having if in index inner insert into is join key left like limit not null offset on or order "
    "outer primary references right rollback select set table then top transaction trigger union "
    "unique update values view when where with";
constexpr const char* kSqlTypes =
    "bigint binary bit blob boolean char date datetime decimal double float int integer numeric "
    "real smallint text time timestamp uuid varbinary varchar";
constexpr const char* kBatchWords =
    "call cd chdir cls copy del dir echo else endlocal erase exit for goto if in md mkdir move "
    "not pause popd pushd rd ren rename rmdir set setlocal shift start title type";
constexpr const char* kPowerShellWords =
    "begin break catch class continue data do dynamicparam else elseif end enum exit filter "
    "finally for foreach from function if in param process return switch throw trap try until "
    "using while";
constexpr const char* kPhpWords =
    "abstract and array as break callable case catch class clone const continue declare default "
    "do echo else elseif empty enum extends false final finally fn for foreach function global "
    "goto if implements include include_once instanceof insteadof interface isset list match "
    "namespace new null or print private protected public readonly require require_once return "
    "static switch this throw trait true try unset use var while xor yield";

void CLike(wxStyledTextCtrl& editor, const Theme& theme, const char* words, const char* types = "") {
    editor.SetLexer(wxSTC_LEX_CPP);
    editor.SetKeyWords(0, words);
    editor.SetKeyWords(1, types);
    // Do not grey out code inside #if blocks that the lexer thinks are inactive.
    editor.SetProperty("lexer.cpp.track.preprocessor", "0");
    editor.SetProperty("lexer.cpp.backquoted.strings", "1");
    Color(editor, theme,
          {{kComment, {wxSTC_C_COMMENT, wxSTC_C_COMMENTLINE, wxSTC_C_COMMENTDOC,
                       wxSTC_C_COMMENTLINEDOC, wxSTC_C_COMMENTDOCKEYWORD,
                       wxSTC_C_COMMENTDOCKEYWORDERROR, wxSTC_C_PREPROCESSORCOMMENT,
                       wxSTC_C_PREPROCESSORCOMMENTDOC}},
           {kNumber, {wxSTC_C_NUMBER}},
           {kString, {wxSTC_C_STRING, wxSTC_C_CHARACTER, wxSTC_C_STRINGEOL, wxSTC_C_VERBATIM,
                      wxSTC_C_REGEX, wxSTC_C_STRINGRAW, wxSTC_C_TRIPLEVERBATIM,
                      wxSTC_C_HASHQUOTEDSTRING}},
           {kKeyword, {wxSTC_C_WORD}},
           {kType, {wxSTC_C_WORD2}},
           {kMeta, {wxSTC_C_PREPROCESSOR}}});
}

void Markup(wxStyledTextCtrl& editor, const Theme& theme, int lexer) {
    editor.SetLexer(lexer);
    editor.SetProperty("fold.html", "1");
    Color(editor, theme,
          {{kComment, {wxSTC_H_COMMENT, wxSTC_H_XCCOMMENT, wxSTC_H_SGML_COMMENT}},
           {kKeyword, {wxSTC_H_TAG, wxSTC_H_TAGUNKNOWN, wxSTC_H_TAGEND}},
           {kVariable, {wxSTC_H_ATTRIBUTE, wxSTC_H_ATTRIBUTEUNKNOWN}},
           {kString, {wxSTC_H_DOUBLESTRING, wxSTC_H_SINGLESTRING, wxSTC_H_CDATA, wxSTC_H_VALUE}},
           {kNumber, {wxSTC_H_NUMBER, wxSTC_H_ENTITY}},
           {kMeta, {wxSTC_H_XMLSTART, wxSTC_H_XMLEND, wxSTC_H_QUESTION, wxSTC_H_SGML_COMMAND}},
           {kComment, {wxSTC_HPHP_COMMENT, wxSTC_HPHP_COMMENTLINE}},
           {kString, {wxSTC_HPHP_HSTRING, wxSTC_HPHP_SIMPLESTRING}},
           {kKeyword, {wxSTC_HPHP_WORD}},
           {kNumber, {wxSTC_HPHP_NUMBER}},
           {kVariable, {wxSTC_HPHP_VARIABLE, wxSTC_HPHP_HSTRING_VARIABLE,
                        wxSTC_HPHP_COMPLEX_VARIABLE}},
           {kComment, {wxSTC_HJ_COMMENT, wxSTC_HJ_COMMENTLINE, wxSTC_HJ_COMMENTDOC}},
           {kString, {wxSTC_HJ_DOUBLESTRING, wxSTC_HJ_SINGLESTRING, wxSTC_HJ_REGEX}},
           {kKeyword, {wxSTC_HJ_KEYWORD}},
           {kNumber, {wxSTC_HJ_NUMBER}}});
}

void SetLanguage(wxStyledTextCtrl& editor, const Theme& theme, Language language) {
    switch (language) {
        case Language::PlainText: editor.SetLexer(wxSTC_LEX_NULL); break;
        case Language::C: CLike(editor, theme, kCWords); break;
        case Language::Cpp: CLike(editor, theme, kCppWords); break;
        case Language::CSharp: CLike(editor, theme, kCSharpWords); break;
        case Language::Java: CLike(editor, theme, kJavaWords); break;
        case Language::JavaScript: CLike(editor, theme, kJavaScriptWords); break;
        case Language::TypeScript: CLike(editor, theme, kTypeScriptWords); break;
        case Language::Go: CLike(editor, theme, kGoWords, kGoTypes); break;
        case Language::Swift: CLike(editor, theme, kSwiftWords); break;
        case Language::Html:
            Markup(editor, theme, wxSTC_LEX_HTML);
            editor.SetKeyWords(1, kJavaScriptWords);
            break;
        case Language::Php:
            Markup(editor, theme, wxSTC_LEX_HTML);
            editor.SetKeyWords(1, kJavaScriptWords);
            editor.SetKeyWords(4, kPhpWords);
            break;
        case Language::Xml: Markup(editor, theme, wxSTC_LEX_XML); break;
        case Language::Python:
            editor.SetLexer(wxSTC_LEX_PYTHON);
            editor.SetKeyWords(0, kPythonWords);
            Color(editor, theme,
                  {{kComment, {wxSTC_P_COMMENTLINE, wxSTC_P_COMMENTBLOCK}},
                   {kNumber, {wxSTC_P_NUMBER}},
                   {kString, {wxSTC_P_STRING, wxSTC_P_CHARACTER, wxSTC_P_TRIPLE,
                              wxSTC_P_TRIPLEDOUBLE, wxSTC_P_STRINGEOL, wxSTC_P_FSTRING,
                              wxSTC_P_FCHARACTER, wxSTC_P_FTRIPLE, wxSTC_P_FTRIPLEDOUBLE}},
                   {kKeyword, {wxSTC_P_WORD}},
                   {kType, {wxSTC_P_CLASSNAME}},
                   {kHeading, {wxSTC_P_DEFNAME}},
                   {kMeta, {wxSTC_P_DECORATOR}}});
            break;
        case Language::Rust:
            editor.SetLexer(wxSTC_LEX_RUST);
            editor.SetKeyWords(0, kRustWords);
            editor.SetKeyWords(1, kRustTypes);
            Color(editor, theme,
                  {{kComment, {wxSTC_RUST_COMMENTBLOCK, wxSTC_RUST_COMMENTLINE,
                               wxSTC_RUST_COMMENTBLOCKDOC, wxSTC_RUST_COMMENTLINEDOC}},
                   {kNumber, {wxSTC_RUST_NUMBER}},
                   {kString, {wxSTC_RUST_STRING, wxSTC_RUST_STRINGR, wxSTC_RUST_CHARACTER,
                              wxSTC_RUST_BYTESTRING, wxSTC_RUST_BYTESTRINGR,
                              wxSTC_RUST_BYTECHARACTER}},
                   {kKeyword, {wxSTC_RUST_WORD}},
                   {kType, {wxSTC_RUST_WORD2}},
                   {kMeta, {wxSTC_RUST_MACRO, wxSTC_RUST_LIFETIME}}});
            break;
        case Language::Ruby:
            editor.SetLexer(wxSTC_LEX_RUBY);
            editor.SetKeyWords(0, kRubyWords);
            Color(editor, theme,
                  {{kComment, {wxSTC_RB_COMMENTLINE, wxSTC_RB_POD}},
                   {kNumber, {wxSTC_RB_NUMBER}},
                   {kString, {wxSTC_RB_STRING, wxSTC_RB_CHARACTER, wxSTC_RB_REGEX,
                              wxSTC_RB_STRING_Q, wxSTC_RB_STRING_QQ, wxSTC_RB_STRING_QW,
                              wxSTC_RB_HERE_Q, wxSTC_RB_HERE_QQ, wxSTC_RB_BACKTICKS}},
                   {kKeyword, {wxSTC_RB_WORD, wxSTC_RB_WORD_DEMOTED}},
                   {kType, {wxSTC_RB_CLASSNAME, wxSTC_RB_MODULE_NAME}},
                   {kHeading, {wxSTC_RB_DEFNAME}},
                   {kVariable, {wxSTC_RB_GLOBAL, wxSTC_RB_SYMBOL, wxSTC_RB_INSTANCE_VAR,
                                wxSTC_RB_CLASS_VAR}}});
            break;
        case Language::Shell:
            editor.SetLexer(wxSTC_LEX_BASH);
            editor.SetKeyWords(0, kShellWords);
            Color(editor, theme,
                  {{kComment, {wxSTC_SH_COMMENTLINE}},
                   {kNumber, {wxSTC_SH_NUMBER}},
                   {kString, {wxSTC_SH_STRING, wxSTC_SH_CHARACTER, wxSTC_SH_BACKTICKS,
                              wxSTC_SH_HERE_DELIM, wxSTC_SH_HERE_Q}},
                   {kKeyword, {wxSTC_SH_WORD}},
                   {kVariable, {wxSTC_SH_SCALAR, wxSTC_SH_PARAM}}});
            break;
        case Language::Batch:
            editor.SetLexer(wxSTC_LEX_BATCH);
            editor.SetKeyWords(0, kBatchWords);
            Color(editor, theme,
                  {{kComment, {wxSTC_BAT_COMMENT}},
                   {kKeyword, {wxSTC_BAT_WORD}},
                   {kHeading, {wxSTC_BAT_LABEL}},
                   {kType, {wxSTC_BAT_COMMAND}},
                   {kVariable, {wxSTC_BAT_IDENTIFIER}}});
            break;
        case Language::PowerShell:
            editor.SetLexer(wxSTC_LEX_POWERSHELL);
            editor.SetKeyWords(0, kPowerShellWords);
            Color(editor, theme,
                  {{kComment, {wxSTC_POWERSHELL_COMMENT, wxSTC_POWERSHELL_COMMENTSTREAM,
                               wxSTC_POWERSHELL_COMMENTDOCKEYWORD}},
                   {kNumber, {wxSTC_POWERSHELL_NUMBER}},
                   {kString, {wxSTC_POWERSHELL_STRING, wxSTC_POWERSHELL_CHARACTER,
                              wxSTC_POWERSHELL_HERE_STRING, wxSTC_POWERSHELL_HERE_CHARACTER}},
                   {kKeyword, {wxSTC_POWERSHELL_KEYWORD}},
                   {kVariable, {wxSTC_POWERSHELL_VARIABLE}}});
            break;
        case Language::Sql:
            editor.SetLexer(wxSTC_LEX_SQL);
            editor.SetKeyWords(0, kSqlWords);
            editor.SetKeyWords(1, kSqlTypes);
            Color(editor, theme,
                  {{kComment, {wxSTC_SQL_COMMENT, wxSTC_SQL_COMMENTLINE, wxSTC_SQL_COMMENTDOC,
                               wxSTC_SQL_COMMENTLINEDOC}},
                   {kNumber, {wxSTC_SQL_NUMBER}},
                   {kString, {wxSTC_SQL_STRING, wxSTC_SQL_CHARACTER}},
                   {kKeyword, {wxSTC_SQL_WORD}},
                   {kType, {wxSTC_SQL_WORD2}},
                   {kVariable, {wxSTC_SQL_QUOTEDIDENTIFIER}}});
            break;
        case Language::Css:
            editor.SetLexer(wxSTC_LEX_CSS);
            Color(editor, theme,
                  {{kComment, {wxSTC_CSS_COMMENT}},
                   {kKeyword, {wxSTC_CSS_TAG, wxSTC_CSS_DIRECTIVE}},
                   {kHeading, {wxSTC_CSS_CLASS, wxSTC_CSS_ID}},
                   {kMeta, {wxSTC_CSS_PSEUDOCLASS, wxSTC_CSS_PSEUDOELEMENT, wxSTC_CSS_IMPORTANT}},
                   {kVariable, {wxSTC_CSS_IDENTIFIER, wxSTC_CSS_IDENTIFIER2,
                                wxSTC_CSS_IDENTIFIER3, wxSTC_CSS_UNKNOWN_IDENTIFIER,
                                wxSTC_CSS_VARIABLE}},
                   {kString, {wxSTC_CSS_VALUE, wxSTC_CSS_DOUBLESTRING, wxSTC_CSS_SINGLESTRING}}});
            break;
        case Language::Json:
            editor.SetLexer(wxSTC_LEX_JSON);
            editor.SetKeyWords(0, "true false null");
            editor.SetProperty("lexer.json.allow.comments", "1");
            editor.SetProperty("lexer.json.escape.sequence", "1");
            Color(editor, theme,
                  {{kComment, {wxSTC_JSON_LINECOMMENT, wxSTC_JSON_BLOCKCOMMENT}},
                   {kNumber, {wxSTC_JSON_NUMBER}},
                   {kString, {wxSTC_JSON_STRING, wxSTC_JSON_STRINGEOL, wxSTC_JSON_URI}},
                   {kVariable, {wxSTC_JSON_PROPERTYNAME}},
                   {kKeyword, {wxSTC_JSON_KEYWORD}},
                   {kMeta, {wxSTC_JSON_ESCAPESEQUENCE}},
                   {kError, {wxSTC_JSON_ERROR}}});
            break;
        case Language::Yaml:
            editor.SetLexer(wxSTC_LEX_YAML);
            editor.SetKeyWords(0, "true false yes no null on off");
            Color(editor, theme,
                  {{kComment, {wxSTC_YAML_COMMENT}},
                   {kVariable, {wxSTC_YAML_IDENTIFIER}},
                   {kKeyword, {wxSTC_YAML_KEYWORD}},
                   {kNumber, {wxSTC_YAML_NUMBER}},
                   {kMeta, {wxSTC_YAML_REFERENCE, wxSTC_YAML_DOCUMENT}},
                   {kString, {wxSTC_YAML_TEXT}},
                   {kError, {wxSTC_YAML_ERROR}}});
            break;
        case Language::Toml:
            editor.SetLexer(wxSTC_LEX_TOML);
            editor.SetKeyWords(0, "true false");
            Color(editor, theme,
                  {{kComment, {wxSTC_TOML_COMMENT}},
                   {kKeyword, {wxSTC_TOML_KEYWORD}},
                   {kNumber, {wxSTC_TOML_NUMBER, wxSTC_TOML_DATETIME}},
                   {kHeading, {wxSTC_TOML_TABLE}},
                   {kVariable, {wxSTC_TOML_KEY}},
                   {kString, {wxSTC_TOML_STRING_SQ, wxSTC_TOML_STRING_DQ,
                              wxSTC_TOML_TRIPLE_STRING_SQ, wxSTC_TOML_TRIPLE_STRING_DQ}},
                   {kError, {wxSTC_TOML_ERROR}}});
            break;
        case Language::Markdown:
            editor.SetLexer(wxSTC_LEX_MARKDOWN);
            Color(editor, theme,
                  {{kHeading, {wxSTC_MARKDOWN_HEADER1, wxSTC_MARKDOWN_HEADER2,
                               wxSTC_MARKDOWN_HEADER3, wxSTC_MARKDOWN_HEADER4,
                               wxSTC_MARKDOWN_HEADER5, wxSTC_MARKDOWN_HEADER6}},
                   {kKeyword, {wxSTC_MARKDOWN_ULIST_ITEM, wxSTC_MARKDOWN_OLIST_ITEM}},
                   {kComment, {wxSTC_MARKDOWN_BLOCKQUOTE, wxSTC_MARKDOWN_STRIKEOUT}},
                   {kType, {wxSTC_MARKDOWN_LINK}},
                   {kString, {wxSTC_MARKDOWN_CODE, wxSTC_MARKDOWN_CODE2,
                              wxSTC_MARKDOWN_CODEBK}}});
            break;
    }
}

void SetUpFolding(wxStyledTextCtrl& editor, const Theme& theme, bool enabled) {
    editor.SetMarginType(1, wxSTC_MARGIN_SYMBOL);
    editor.SetMarginMask(1, wxSTC_MASK_FOLDERS);
    editor.SetMarginSensitive(1, true);
    editor.SetMarginWidth(1, enabled ? editor.FromDIP(14) : 0);
    editor.SetFoldMarginColour(true, wxColour(theme.margin));
    editor.SetFoldMarginHiColour(true, wxColour(theme.margin));

    const int markers[][2] = {{wxSTC_MARKNUM_FOLDER, wxSTC_MARK_BOXPLUS},
                              {wxSTC_MARKNUM_FOLDEROPEN, wxSTC_MARK_BOXMINUS},
                              {wxSTC_MARKNUM_FOLDERSUB, wxSTC_MARK_VLINE},
                              {wxSTC_MARKNUM_FOLDERTAIL, wxSTC_MARK_LCORNER},
                              {wxSTC_MARKNUM_FOLDEREND, wxSTC_MARK_BOXPLUSCONNECTED},
                              {wxSTC_MARKNUM_FOLDEROPENMID, wxSTC_MARK_BOXMINUSCONNECTED},
                              {wxSTC_MARKNUM_FOLDERMIDTAIL, wxSTC_MARK_TCORNER}};
    for (const auto& marker : markers) {
        editor.MarkerDefine(marker[0], marker[1], wxColour(theme.margin),
                            wxColour(theme.marginText));
    }
    editor.SetAutomaticFold(wxSTC_AUTOMATICFOLD_SHOW | wxSTC_AUTOMATICFOLD_CLICK |
                            wxSTC_AUTOMATICFOLD_CHANGE);
    editor.SetProperty("fold", enabled ? "1" : "0");
    editor.SetProperty("fold.compact", "0");
    editor.SetProperty("fold.comment", "1");
}

}  // namespace

void ApplyHighlighting(wxStyledTextCtrl& editor, Language language, bool dark) {
    const Theme& theme = dark ? kDark : kLight;

    editor.FoldAll(wxSTC_FOLDACTION_EXPAND);  // nothing may stay hidden without a marker
    editor.ClearDocumentStyle();

    editor.StyleResetDefault();
    editor.StyleSetFont(wxSTC_STYLE_DEFAULT,
                        wxFont(wxFontInfo(11).Family(wxFONTFAMILY_TELETYPE)));
    editor.StyleSetForeground(wxSTC_STYLE_DEFAULT, wxColour(theme.text));
    editor.StyleSetBackground(wxSTC_STYLE_DEFAULT, wxColour(theme.background));
    editor.StyleClearAll();
    editor.StyleSetForeground(wxSTC_STYLE_LINENUMBER, wxColour(theme.marginText));
    editor.StyleSetBackground(wxSTC_STYLE_LINENUMBER, wxColour(theme.margin));
    editor.SetCaretForeground(wxColour(theme.text));
    editor.SetSelBackground(true, wxColour(theme.selection));
    editor.SetAdditionalCaretForeground(wxColour(theme.text));
    editor.StyleSetBackground(wxSTC_STYLE_BRACELIGHT, wxColour(theme.selection));
    editor.StyleSetBold(wxSTC_STYLE_BRACELIGHT, true);
    editor.StyleSetForeground(wxSTC_STYLE_BRACEBAD, wxColour(theme.kind[kError]));
    editor.StyleSetBold(wxSTC_STYLE_BRACEBAD, true);

    SetLanguage(editor, theme, language);
    // After the lexer: fold settings belong to it and are lost when it changes.
    SetUpFolding(editor, theme, language != Language::PlainText);
    editor.Colourise(0, -1);
}
