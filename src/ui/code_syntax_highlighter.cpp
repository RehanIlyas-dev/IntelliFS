#include "code_syntax_highlighter.h"

#include <QColor>
#include <QFont>
#include <QRegularExpression>
#include <QTextDocument>

CodeSyntaxHighlighter::CodeSyntaxHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document),
      language_(QStringLiteral("Plain Text")),
      blockComments_(false)
{
    commentFormat_.setForeground(QColor(0, 110, 40));
    commentFormat_.setFontItalic(true);
}

QString CodeSyntaxHighlighter::languageName() const
{
    return language_;
}

void CodeSyntaxHighlighter::setLanguageFromExtension(const QString &extension)
{
    const QString normalized = extension.trimmed().toLower();
    const QString suffix = normalized.startsWith('.') ? normalized.mid(1) : normalized;

    if (suffix == QStringLiteral("cpp") || suffix == QStringLiteral("cc") ||
        suffix == QStringLiteral("cxx") || suffix == QStringLiteral("h") ||
        suffix == QStringLiteral("hpp") || suffix == QStringLiteral("hh") ||
        suffix == QStringLiteral("c"))
    {
        language_ = QStringLiteral("C/C++");
    }
    else if (suffix == QStringLiteral("py") || suffix == QStringLiteral("pyw"))
    {
        language_ = QStringLiteral("Python");
    }
    else if (suffix == QStringLiteral("java"))
    {
        language_ = QStringLiteral("Java");
    }
    else if (suffix == QStringLiteral("js") || suffix == QStringLiteral("mjs") ||
             suffix == QStringLiteral("jsx") || suffix == QStringLiteral("ts") ||
             suffix == QStringLiteral("tsx"))
    {
        language_ = QStringLiteral("JavaScript/TypeScript");
    }
    else if (suffix == QStringLiteral("cs"))
    {
        language_ = QStringLiteral("C#");
    }
    else if (suffix == QStringLiteral("json"))
    {
        language_ = QStringLiteral("JSON");
    }
    else if (suffix == QStringLiteral("html") || suffix == QStringLiteral("htm") ||
             suffix == QStringLiteral("xml"))
    {
        language_ = QStringLiteral("HTML/XML");
    }
    else if (suffix == QStringLiteral("sql"))
    {
        language_ = QStringLiteral("SQL");
    }
    else if (suffix == QStringLiteral("sh") || suffix == QStringLiteral("bash") ||
             suffix == QStringLiteral("zsh"))
    {
        language_ = QStringLiteral("Shell");
    }
    else
    {
        language_ = QStringLiteral("Plain Text");
    }

    buildRules(language_);
    rehighlight();
}

void CodeSyntaxHighlighter::buildRules(const QString &language)
{
    rules_.clear();
    lineCommentToken_.clear();
    blockComments_ = false;

    if (language == QStringLiteral("Plain Text"))
    {
        return;
    }

    QTextCharFormat keywordFormat;
    keywordFormat.setForeground(QColor(0, 0, 140));
    keywordFormat.setFontWeight(QFont::Bold);

    QTextCharFormat stringFormat;
    stringFormat.setForeground(QColor(160, 0, 0));

    QTextCharFormat numberFormat;
    numberFormat.setForeground(QColor(128, 0, 128));

    QStringList keywords;
    QString stringPattern = QStringLiteral("\"(?:\\\\.|[^\"\\\\])*\"|'(?:\\\\.|[^'\\\\])*'");

    if (language == QStringLiteral("C/C++") || language == QStringLiteral("Java") ||
        language == QStringLiteral("JavaScript/TypeScript") || language == QStringLiteral("C#"))
    {
        keywords << QStringLiteral("auto") << QStringLiteral("bool") << QStringLiteral("break")
                 << QStringLiteral("case") << QStringLiteral("catch") << QStringLiteral("char")
                 << QStringLiteral("class") << QStringLiteral("const") << QStringLiteral("continue")
                 << QStringLiteral("default") << QStringLiteral("delete") << QStringLiteral("do")
                 << QStringLiteral("double") << QStringLiteral("else") << QStringLiteral("enum")
                 << QStringLiteral("export") << QStringLiteral("extends") << QStringLiteral("false")
                 << QStringLiteral("final") << QStringLiteral("float") << QStringLiteral("for")
                 << QStringLiteral("function") << QStringLiteral("if") << QStringLiteral("import")
                 << QStringLiteral("int") << QStringLiteral("interface") << QStringLiteral("let")
                 << QStringLiteral("long") << QStringLiteral("namespace") << QStringLiteral("new")
                 << QStringLiteral("null") << QStringLiteral("nullptr") << QStringLiteral("package")
                 << QStringLiteral("private") << QStringLiteral("protected") << QStringLiteral("public")
                 << QStringLiteral("return") << QStringLiteral("short") << QStringLiteral("signed")
                 << QStringLiteral("sizeof") << QStringLiteral("static") << QStringLiteral("struct")
                 << QStringLiteral("switch") << QStringLiteral("template") << QStringLiteral("this")
                 << QStringLiteral("throw") << QStringLiteral("true") << QStringLiteral("try")
                 << QStringLiteral("typedef") << QStringLiteral("typename") << QStringLiteral("unsigned")
                 << QStringLiteral("using") << QStringLiteral("var") << QStringLiteral("virtual")
                 << QStringLiteral("void") << QStringLiteral("volatile") << QStringLiteral("while");
        lineCommentToken_ = QStringLiteral("//");
        blockComments_ = true;
    }
    else if (language == QStringLiteral("Python"))
    {
        keywords << QStringLiteral("and") << QStringLiteral("as") << QStringLiteral("assert")
                 << QStringLiteral("async") << QStringLiteral("await") << QStringLiteral("break")
                 << QStringLiteral("class") << QStringLiteral("continue") << QStringLiteral("def")
                 << QStringLiteral("del") << QStringLiteral("elif") << QStringLiteral("else")
                 << QStringLiteral("except") << QStringLiteral("False") << QStringLiteral("finally")
                 << QStringLiteral("for") << QStringLiteral("from") << QStringLiteral("global")
                 << QStringLiteral("if") << QStringLiteral("import") << QStringLiteral("in")
                 << QStringLiteral("is") << QStringLiteral("lambda") << QStringLiteral("None")
                 << QStringLiteral("nonlocal") << QStringLiteral("not") << QStringLiteral("or")
                 << QStringLiteral("pass") << QStringLiteral("raise") << QStringLiteral("return")
                 << QStringLiteral("self") << QStringLiteral("True") << QStringLiteral("try")
                 << QStringLiteral("while") << QStringLiteral("with") << QStringLiteral("yield");
        lineCommentToken_ = QStringLiteral("#");
    }
    else if (language == QStringLiteral("JSON"))
    {
        keywords << QStringLiteral("true") << QStringLiteral("false") << QStringLiteral("null");
        stringPattern = QStringLiteral("\"(?:\\\\.|[^\"\\\\])*\"");
    }
    else if (language == QStringLiteral("HTML/XML"))
    {
        lineCommentToken_ = QStringLiteral("<!--");
        rules_.append({QRegularExpression(QStringLiteral("<[^>]+>")), keywordFormat});
    }
    else if (language == QStringLiteral("SQL"))
    {
        keywords << QStringLiteral("SELECT") << QStringLiteral("FROM") << QStringLiteral("WHERE")
                 << QStringLiteral("INSERT") << QStringLiteral("INTO") << QStringLiteral("VALUES")
                 << QStringLiteral("UPDATE") << QStringLiteral("SET") << QStringLiteral("DELETE")
                 << QStringLiteral("CREATE") << QStringLiteral("TABLE") << QStringLiteral("DROP")
                 << QStringLiteral("JOIN") << QStringLiteral("ON") << QStringLiteral("GROUP")
                 << QStringLiteral("ORDER") << QStringLiteral("BY") << QStringLiteral("AND")
                 << QStringLiteral("OR") << QStringLiteral("NOT") << QStringLiteral("NULL")
                 << QStringLiteral("PRIMARY") << QStringLiteral("KEY");
        lineCommentToken_ = QStringLiteral("--");
    }
    else if (language == QStringLiteral("Shell"))
    {
        keywords << QStringLiteral("if") << QStringLiteral("then") << QStringLiteral("else")
                 << QStringLiteral("elif") << QStringLiteral("fi") << QStringLiteral("for")
                 << QStringLiteral("in") << QStringLiteral("do") << QStringLiteral("done")
                 << QStringLiteral("while") << QStringLiteral("case") << QStringLiteral("esac")
                 << QStringLiteral("function") << QStringLiteral("return") << QStringLiteral("exit")
                 << QStringLiteral("export") << QStringLiteral("local") << QStringLiteral("echo")
                 << QStringLiteral("cd") << QStringLiteral("set");
        lineCommentToken_ = QStringLiteral("#");
    }

    if (!keywords.isEmpty())
    {
        rules_.append({QRegularExpression(
                           QStringLiteral("\\b(?:%1)\\b").arg(keywords.join('|'))),
                       keywordFormat});
    }

    rules_.append({QRegularExpression(stringPattern), stringFormat});
    rules_.append({QRegularExpression(QStringLiteral("\\b\\d+(?:\\.\\d+)?\\b")), numberFormat});
}

void CodeSyntaxHighlighter::highlightBlock(const QString &text)
{
    if (language_ == QStringLiteral("Plain Text"))
    {
        return;
    }

    int state = previousBlockState();
    int index = 0;

    while (index < text.size())
    {
        if (state == 1)
        {
            const int end = text.indexOf(QStringLiteral("*/"), index);

            if (end < 0)
            {
                setFormat(index, text.size() - index, commentFormat_);
                break;
            }

            setFormat(index, end + 2 - index, commentFormat_);
            index = end + 2;
            state = 0;
            continue;
        }

        if (blockComments_ && text.mid(index, 2) == QStringLiteral("/*"))
        {
            const int end = text.indexOf(QStringLiteral("*/"), index + 2);

            if (end < 0)
            {
                setFormat(index, text.size() - index, commentFormat_);
                state = 1;
                break;
            }

            setFormat(index, end + 2 - index, commentFormat_);
            index = end + 2;
            continue;
        }

        if (!lineCommentToken_.isEmpty() && text.mid(index, lineCommentToken_.size()) == lineCommentToken_)
        {
            setFormat(index, text.size() - index, commentFormat_);
            break;
        }

        bool matched = false;

        for (const Rule &rule : rules_)
        {
            const QRegularExpressionMatch match = rule.pattern.match(text, index);

            if (match.hasMatch() && match.capturedStart() == index)
            {
                setFormat(index, match.capturedLength(), rule.format);
                index += match.capturedLength();
                matched = true;
                break;
            }
        }

        if (!matched)
        {
            index++;
        }
    }

    setCurrentBlockState(state);
}
