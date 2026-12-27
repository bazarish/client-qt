// Bazarish project (c) 2026
#include "CatalogWords.hpp"

#include <QList>
#include <QString>

namespace bazarish::app {

std::vector<std::string> catalogWords(const std::string& text)
{
    const QString folded
        = QString::fromStdString(text).normalized(QString::NormalizationForm_D).toCaseFolded();
    std::vector<std::string> words;
    QString word;
    const auto endWord = [&words, &word]() {
        if (!word.isEmpty()) {
            words.push_back(word.toStdString());
            word.clear();
        }
    };
    for (const char32_t point : folded.toUcs4()) {
        if (QChar::isLetterOrNumber(point)) {
            word.append(QChar::fromUcs4(point));
        } else if (!QChar::isMark(point)) {
            endWord();
        }
    }
    endWord();
    return words;
}

}  // namespace bazarish::app
