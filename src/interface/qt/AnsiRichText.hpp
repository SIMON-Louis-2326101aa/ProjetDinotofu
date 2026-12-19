// EN: AnsiRichText.hpp converts Dinotofu ANSI terminal color sequences into safe Qt rich HTML.
// FR: AnsiRichText.hpp convertit les séquences couleur ANSI de Dinotofu en HTML riche sécurisé pour Qt.

#ifndef ANSIRICHTEXT_HPP
#define ANSIRICHTEXT_HPP

#include <QString>
#include <string>

namespace AnsiRichText
{
    QString toHtml(const std::string& ansiText);
    QString stripAnsi(const std::string& ansiText);
    QString hpColorHex(int hp, int maxHp);
}

#endif
