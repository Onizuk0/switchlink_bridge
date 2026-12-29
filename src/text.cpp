#include "text.hpp"
#include <QSettings>
namespace slb {
const QStringList Text::codes={"en","ru","zh","ja","ko","es","pt","de"};
const QStringList Text::languages={"English","Русский","简体中文","日本語","한국어","Español","Português","Deutsch"};
namespace {
constexpr const char *words[][8]={
#define WORD(key,en,ru,zh,ja,ko,es,pt,de) {en,ru,zh,ja,ko,es,pt,de},
#include "strings.inc"
#undef WORD
};
static_assert(std::size(words)==int(K::Count));
}
Text::Text() {
    QSettings settings;
    auto code=settings.contains("ru") ? (settings.value("ru").toBool() ? "ru" : "en") : QStringLiteral("en");
    lang=std::max(0,int(codes.indexOf(settings.value("language",code).toString())));
}
void Text::select(int index) {
    if (index<0 || index>=codes.size()) return;
    lang=index;
    QSettings().setValue("language",codes[lang]);
}
QString Text::operator()(K key) const { return QString::fromUtf8(words[int(key)][lang]); }
}
