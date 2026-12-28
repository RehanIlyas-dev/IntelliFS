#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QSpinBox;

struct FileFilterSpec
{
    QString name;
    QString extension;
    QString category;
    QString rootPath;
    int minSize = 0;
    int maxSize = -1;
};

class AdvancedFilterDialog final : public QDialog
{
public:
    explicit AdvancedFilterDialog(const QString &currentDirectoryPath, QWidget *parent = nullptr);

    FileFilterSpec filterSpec() const;

private:
    void validate();

    QLineEdit *nameEdit_;
    QLineEdit *extensionEdit_;
    QComboBox *categoryCombo_;
    QSpinBox *minSizeSpin_;
    QSpinBox *maxSizeSpin_;
    QComboBox *scopeCombo_;
    QLineEdit *rootPathEdit_;
    QLabel *errorLabel_;
    QDialogButtonBox *buttons_;
};
