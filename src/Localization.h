#pragma once
#include <QTranslator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

// Embedded, source-keyed catalogs. Metadata and lyrics never pass through here.
class Localization final : public QTranslator {
public:
 Localization() {
  QFile en(":/translations/en.json"), pt(":/translations/pt_BR.json");
  if(en.open(QIODevice::ReadOnly))m_en=QJsonDocument::fromJson(en.readAll()).object();
  if(pt.open(QIODevice::ReadOnly))m_pt=QJsonDocument::fromJson(pt.readAll()).object();
 }
 QString language="en";
 bool isEmpty() const override {return false;}
 QString translate(const char *context,const char *source,const char *,int) const override {
  if(QByteArray(context)!="Sonar")return {};
  return text(QString::fromUtf8(source));
 }
 QString text(const QString &source) const {
  const auto &catalog=language=="pt_BR"?m_pt:m_en;
  if(catalog.contains(source))return catalog[source].toString();
  // Backend diagnostics can include an untranslated OS error or path.
  // Translate only known prefixes/suffixes, never arbitrary substrings.
  if(language=="en"){
   const QString suffix=" As alterações desta sessão não serão salvas.";
   if(source.endsWith(suffix))return text(source.chopped(suffix.size()))+m_en[suffix].toString();
   for(auto i=catalog.begin();i!=catalog.end();++i)
    if(i.key().endsWith(": ")&&source.startsWith(i.key()))return i.value().toString()+text(source.mid(i.key().size()));
  }
  return source;
 }
private:
 QJsonObject m_en,m_pt;
};
