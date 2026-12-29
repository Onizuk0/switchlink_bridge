#pragma once
#include <QStringList>
namespace slb {
enum class K {
#define WORD(key,...) key,
#include "strings.inc"
#undef WORD
    Count
};
struct Text {
    static const QStringList codes, languages;
    int lang;
    Text();
    void select(int index);
    QString operator()(K key) const;
};
}
