#include "PresetStore.h"
#include "ProfilePaths.h"
#include <QCryptographicHash>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <algorithm>
namespace {
constexpr qsizetype MaxFileBytes=4*1024*1024;
constexpr qsizetype MaxBatchBytes=32*1024*1024;
constexpr int MaxPresets=4096;
QByteArray digest(const QByteArray &bytes){return QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();}
QString safeStem(QString name){
 name.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*\\x{0000}-\\x{001f}]")),"_");
 name=name.left(100);while(name.endsWith('.')||name.endsWith(' '))name.chop(1);
 if(name.isEmpty())name="Preset";
 if(QRegularExpression("^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])($|\\.)",QRegularExpression::CaseInsensitiveOption).match(name).hasMatch())name.prepend('_');
 return name;
}
}
QString PresetStore::userDirectory(){return sonarPath(QStandardPaths::AppDataLocation)+"/projectM/presets";}
PresetStore::Catalog PresetStore::scan(const QString &builtins,const QString &imported){
 struct Entry {QString path,name;};QList<Entry> entries;
 for(const auto &root:{builtins,imported}){
  if(root.isEmpty()||!QDir(root).exists())continue;
  QDirIterator files(root,QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
  while(files.hasNext()&&entries.size()<MaxPresets){
   const auto path=files.next();const QFileInfo info(path);
   if(info.suffix().compare("milk",Qt::CaseInsensitive)!=0||info.size()>MaxFileBytes)continue;
   entries.append({QDir::cleanPath(info.absoluteFilePath()),info.completeBaseName()});
  }
 }
 std::sort(entries.begin(),entries.end(),[](const Entry &a,const Entry &b){const int order=QString::compare(a.name,b.name,Qt::CaseInsensitive);return order?order<0:a.path<b.path;});
 Catalog result;for(const auto &entry:entries){if(result.paths.contains(entry.path))continue;result.paths.append(entry.path);result.names.append(entry.name);}return result;
}
QVariantMap PresetStore::importFiles(const QVariantList &urls,const QString &builtins,const QString &destination){
 int imported=0,duplicates=0;qsizetype budget=0;QVariantList errors;QString selected;
 auto catalog=scan(builtins,destination);
 // Content identity avoids adding the same effect under a different filename.
 QHash<QByteArray,QString> known;
 qsizetype indexedBytes=0;
 for(const auto &path:catalog.paths){
  QFile file(path);const QString folder=QFileInfo(path).dir().dirName();
  const bool managed=path.startsWith(QDir(destination).absolutePath()+"/")&&QRegularExpression("^[0-9a-f]{64}$").match(folder).hasMatch();
  if(managed){known.insert(folder.toLatin1(),path);continue;}
  if(indexedBytes>=MaxBatchBytes)continue;
  if(file.open(QIODevice::ReadOnly)){const auto data=file.read(MaxFileBytes+1);indexedBytes+=data.size();known.insert(digest(data),path);}
 }
 for(int i=0;i<urls.size();++i){
  const auto url=urls[i].toUrl();const auto path=url.toLocalFile();const QFileInfo info(path);
  auto fail=[&](const QString &message){errors.append(QVariantMap{{"file",info.fileName()},{"message",message}});};
  if(i>=128){fail("Limite de 128 arquivos por importação.");break;}
  if(!url.isLocalFile()||!info.isFile()||info.isSymLink()||info.suffix().compare("milk",Qt::CaseInsensitive)!=0){fail("Selecione um arquivo .milk local.");continue;}
  QFile file(path);if(info.size()>MaxFileBytes||!file.open(QIODevice::ReadOnly)){fail("Arquivo indisponível ou maior que 4 MiB.");continue;}
  const auto data=file.read(MaxFileBytes+1);budget+=data.size();
  if(data.size()>MaxFileBytes||budget>MaxBatchBytes){fail("Limite de tamanho da importação excedido.");continue;}
  if(data.contains('\0')||!data.toLower().contains("[preset00]")){fail("Formato de preset não reconhecido.");continue;}
  const auto hash=digest(data);
  if(known.contains(hash)){
   QFile existing(known.value(hash));
   if(existing.open(QIODevice::ReadOnly)&&digest(existing.read(MaxFileBytes+1))==hash){++duplicates;selected=known.value(hash);continue;}
  }
  if(catalog.paths.size()+imported>=MaxPresets){fail("Limite de presets atingido.");continue;}
  const QString folder=QDir(destination).absoluteFilePath(QString::fromLatin1(hash));
  if(QFileInfo(folder).isSymLink()||!QDir().mkpath(folder)){fail("Não foi possível criar a pasta do preset.");continue;}
  const QString target=QDir(folder).filePath(safeStem(info.completeBaseName())+".milk");
  if(QFileInfo::exists(target)){fail("O destino já existe e não será substituído.");continue;}
  QSaveFile output(target);if(!output.open(QIODevice::WriteOnly)||output.write(data)!=data.size()||!output.commit()){fail("Não foi possível salvar o preset no perfil.");continue;}
  ++imported;known.insert(hash,target);selected=target;
 }
 return {{"imported",imported},{"duplicates",duplicates},{"errors",errors},{"selectedPath",selected}};
}
