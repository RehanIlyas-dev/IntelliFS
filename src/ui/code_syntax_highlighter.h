#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>
#include <QString>

class QTextDocument;

class CodeSyntaxHighlighter final : public QSyntaxHighlighter
{
public:
    explicit CodeSyntaxHighlighter(QTextDocument *document);

    void setLanguageFromExtension(const QString &extension);
    QString languageName() const;

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule
    {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    void buildRules(const QString &language);

    QString language_;
    QVector<Rule> rules_;
    QTextCharFormat commentFormat_;
    QString lineCommentToken_;
    bool blockComments_;
};
