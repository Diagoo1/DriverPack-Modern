#include "ui_font.h"
#include <QApplication>
#include <QFontDatabase>
#include <QWidget>
#include <QFont>

namespace UiFont {
static QString selected=QStringLiteral("Sidra DPM");
static bool loaded=false,available=false;
static void load(){
    if(loaded || !qApp)return;
    loaded=true;available=true;
    const char *files[]={"SidraDPM-Regular.ttf","SidraDPM-Bold.ttf"};
    for(const char *file:files){const int id=QFontDatabase::addApplicationFont(QStringLiteral(":/sdio/assets/fonts/")+QString::fromLatin1(file));available=available && id>=0;}
}
QString family(){load();return selected;}
bool embeddedFontsAvailable(){load();return available;}
// The Windows fonts for the scripts the own family lacks, newest first and the Windows XP one last. Naming them
// keeps all characters of a text in one font; left alone, Qt takes some from a Japanese font and some from another.
static QStringList scriptFonts(const QString &language){
    if(language==QStringLiteral("chinese_cn"))return QStringList()<<QStringLiteral("Microsoft YaHei UI")<<QStringLiteral("Microsoft YaHei")<<QStringLiteral("SimSun");
    if(language==QStringLiteral("chinese_tw"))return QStringList()<<QStringLiteral("Microsoft JhengHei UI")<<QStringLiteral("Microsoft JhengHei")<<QStringLiteral("PMingLiU");
    if(language==QStringLiteral("japanese"))return QStringList()<<QStringLiteral("Yu Gothic UI")<<QStringLiteral("Meiryo UI")<<QStringLiteral("Meiryo")<<QStringLiteral("MS UI Gothic");
    if(language==QStringLiteral("korean"))return QStringList()<<QStringLiteral("Malgun Gothic")<<QStringLiteral("Gulim");
    if(language==QStringLiteral("thai"))return QStringList()<<QStringLiteral("Leelawadee UI")<<QStringLiteral("Leelawadee")<<QStringLiteral("Tahoma");
    return QStringList();
}
void applyLanguage(const QString &language){
    // One family covers Arabic, Latin, Cyrillic and Vietnamese; other scripts use a Windows font.
    load();
    if(!qApp)return;
    QFont::removeSubstitutions(selected);
    const QStringList windowsFonts=scriptFonts(language);
    if(!windowsFonts.isEmpty())QFont::insertSubstitutions(selected,windowsFonts);
    QFont font(selected);font.setPixelSize(13); // pixels, like the style sheet: point sizes drift with the Windows DPI
    font.setStyleHint(QFont::SansSerif);font.setStyleStrategy(QFont::PreferQuality);font.setHintingPreference(QFont::PreferFullHinting);qApp->setFont(font);
    // Explicit heading sizes and weights survive a live language switch.
    const auto widgets=QApplication::allWidgets();
    for(QWidget *widget:widgets){QFont face=widget->font();face.setFamily(selected);face.setStyleStrategy(QFont::PreferQuality);face.setHintingPreference(QFont::PreferFullHinting);widget->setFont(face);}
}
}
