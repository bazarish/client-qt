// Bazarish project (c) 2026
#include "ChatPreview.hpp"
#include "TestUtil.hpp"

#include <cstdio>
#include <cstdlib>

using bazarish::app::TranscriptStore;
using bazarish::app::chatPreviewOf;

namespace {

QString previewOf(const char* const text, const char* const author = "")
{
    TranscriptStore::LastMessage last;
    last.text = QString::fromUtf8(text);
    last.type = QStringLiteral("text");
    last.author = QString::fromUtf8(author);
    return chatPreviewOf(last);
}

}  // namespace

int main()
try {
    CHECK(previewOf("**loud** and *soft* and ~~gone~~")
        == QStringLiteral("loud and soft and gone"));
    CHECK(previewOf("press !!/help!! now") == QStringLiteral("press /help now"));
    CHECK(previewOf("ask !bob at https://example.i2p/a_b")
        == QStringLiteral("ask !bob at https://example.i2p/a_b"));
    CHECK(previewOf("run ```make **all**``` now") == QStringLiteral("run make **all** now"));
    CHECK(previewOf("2*3*4 and a ~~ lone pair")
        == QStringLiteral("2*3*4 and a ~~ lone pair"));
    CHECK(previewOf("**~~both~~**") == QStringLiteral("~~both~~"));
    CHECK(previewOf("**news**", "**Ann**") == QStringLiteral("**Ann**: news"));

    TranscriptStore::LastMessage file;
    file.type = QStringLiteral("file");
    file.attachment = QStringLiteral("**draft**.txt");
    CHECK(chatPreviewOf(file).endsWith(QStringLiteral(" **draft**.txt")));
    CHECK(chatPreviewOf(file).startsWith(QStringLiteral("[file] ")));
    file.mime = QStringLiteral("inode/directory");
    CHECK(chatPreviewOf(file) == QStringLiteral("[folder] **draft**.txt"));

    TranscriptStore::LastMessage reaction;
    reaction.type = QStringLiteral("story.reaction");
    reaction.text = QString::fromUtf8("\xf0\x9f\x94\xa5");
    CHECK(chatPreviewOf(reaction) == QStringLiteral("Reaction to the story: ") + reaction.text);

    std::printf("TestChatPreview: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
