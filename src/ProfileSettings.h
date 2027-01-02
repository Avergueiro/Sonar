#pragma once
#include <QSettings>
// Copy app preferences only into an empty destination. Never write to the source.
inline bool migrateLegacyPreferences(QSettings &source,QSettings &destination){
 source.setFallbacksEnabled(false);destination.setFallbacksEnabled(false);
 if(!destination.allKeys().isEmpty())return false;
 bool copied=false;
 for(const auto &key:source.allKeys())if(key.startsWith("interface/")){destination.setValue(key,source.value(key));copied=true;}
 if(copied){destination.setValue("profile/legacyRegistryImported",true);destination.sync();}
 return copied&&destination.status()==QSettings::NoError;
}
