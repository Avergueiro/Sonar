#pragma once
#include <QObject>
#include <QVariantList>
#include <QSet>
#include <QHash>
#include <QUrl>
#include <QStringList>
#include <QTimer>
#include <QSemaphore>
class MetadataReader;
class QThread;
class LibraryStore;

class Catalog final : public QObject {
 Q_OBJECT
 Q_PROPERTY(QStringList playlistNames READ playlistNames NOTIFY playlistsChanged)
 Q_PROPERTY(int activePlaylistIndex READ activePlaylistIndex NOTIFY playlistsChanged)
 Q_PROPERTY(QVariantList tracks READ tracks NOTIFY changed)
 Q_PROPERTY(int playlistCount READ playlistCount NOTIFY playbackQueueChanged)
 Q_PROPERTY(QString playbackIdsJson READ playbackIdsJson NOTIFY playbackQueueChanged)
 Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
 Q_PROPERTY(bool demo READ demo CONSTANT)
 Q_PROPERTY(int metadataPending READ metadataPending NOTIFY metadataProgressChanged)
 Q_PROPERTY(bool libraryReady READ libraryReady NOTIFY storageChanged)
 Q_PROPERTY(bool storageWritable READ storageWritable NOTIFY storageChanged)
 Q_PROPERTY(bool saving READ saving NOTIFY storageChanged)
 Q_PROPERTY(QString storageError READ storageError NOTIFY storageChanged)
 Q_PROPERTY(QStringList folders READ folders NOTIFY foldersChanged)
public:
 explicit Catalog(QObject *parent=nullptr,bool demo=true,const QString &databasePath={});
 ~Catalog() override;
 int metadataPending() const {return m_metadataPending;}
 bool scanning() const {return m_scanner!=nullptr||!m_scanQueue.isEmpty();}
 bool libraryReady() const {return m_ready;}
 bool storageWritable() const {return !m_store||m_storeUsable;}
 bool saving() const {return m_saving;}
 QString storageError() const {return m_storageError;}
 QStringList folders() const {return m_folders;}
 Q_INVOKABLE QVariantList artistEntries() const;
 Q_INVOKABLE QVariantMap artistCollection(const QString &artistId) const;
 Q_INVOKABLE QVariantList albumTracks(const QString &albumId) const;
 Q_INVOKABLE QUrl artistPhoto(const QString &artistId) const;
 Q_INVOKABLE QVariantList playlistEntries() const;
 Q_INVOKABLE QVariantList exploreCandidates() const;
 Q_INVOKABLE bool saveSelection(const QString &name,const QStringList &ids,const QVariantMap &rule);
 Q_INVOKABLE bool addTracksToPlaylist(const QString &playlistId,const QStringList &ids);
 Q_INVOKABLE void detachPlayback();
 Q_INVOKABLE QStringList playlistTrackIds(const QString &id) const;
 QStringList playlistNames() const;
 int activePlaylistIndex() const;
 Q_INVOKABLE bool createPlaylist(const QString &name,bool copyCurrent=false);
 Q_INVOKABLE bool renamePlaylist(const QString &name);
 Q_INVOKABLE bool renamePlaylistById(const QString &id,const QString &name);
 Q_INVOKABLE bool duplicatePlaylist(const QString &id,const QString &name);
 Q_INVOKABLE bool deletePlaylistById(const QString &id);
 Q_INVOKABLE bool deletePlaylist();
 Q_INVOKABLE bool selectPlaylist(int index);
 Q_INVOKABLE bool addFolder(const QUrl &folder);
 Q_INVOKABLE void removeFolder(const QString &path);
 Q_INVOKABLE void rescanFolders();
 Q_INVOKABLE void retrySave();
 Q_INVOKABLE void removeFromLibrary(const QStringList &ids);
 Q_INVOKABLE void removeFromPlaylist(const QStringList &ids);
 Q_INVOKABLE void clearPlaylist();
 Q_INVOKABLE void reorderPlaylist(const QStringList &ids);
 bool demo() const {return m_demo;}
 int playlistCount() const;
 QString playbackIdsJson() const;
 Q_INVOKABLE QString eligiblePlaybackIdsJson(const QStringList &ids) const;
 Q_INVOKABLE QStringList orderPlaybackIds(const QStringList &ids,int column,bool ascending) const;
 Q_INVOKABLE QVariantMap playbackNeighbor(const QString &current,int direction,bool wrap) const;
 Q_INVOKABLE QVariantMap queueNeighbor(const QStringList &ids,const QString &current,int direction,bool wrap) const;
 Q_INVOKABLE QVariantMap trackById(const QString &id) const;
 Q_INVOKABLE QStringList retainPlaylistIds(const QStringList &ids) const;
 Q_INVOKABLE QStringList idsForTracks(const QVariantList &tracks) const;
 Q_INVOKABLE int indexOfTrack(const QVariantList &tracks,const QString &id) const;
 Q_INVOKABLE int totalSeconds(const QVariantList &tracks) const;
 Q_INVOKABLE QVariantMap firstTrack(int view,const QString &query,int column,bool ascending) const;
 Q_INVOKABLE bool addPlaylist(const QUrl &file);
 Q_INVOKABLE bool addFilesAsync(const QVariantList &files);
 Q_INVOKABLE QVariantList filteredTracks(int view,const QString &query,int column,bool ascending) const {return filterTracks(tracks(),view,query,column,ascending);}
 Q_INVOKABLE QVariantList filterTracks(const QVariantList &tracks,int view,const QString &query,int column,bool ascending) const;
 Q_INVOKABLE QVariantList resolveIds(const QStringList &ids) const;
 Q_INVOKABLE void prioritizeMetadata(const QStringList &ids);
 Q_INVOKABLE void setMetadataPaused(bool paused);
 Q_INVOKABLE QString addFiles(const QVariantList &files);
 Q_INVOKABLE QStringList replacePlaybackFiles(const QVariantList &files);
 Q_INVOKABLE QStringList replacePlaybackIds(const QStringList &ids);
 Q_INVOKABLE bool appendPlaybackId(const QString &id);
 void updateMetadata(const QUrl &source,const QVariantMap &metadata);
 QVariantList tracks() const;
 Q_INVOKABLE void toggleLiked(const QString &id);
 Q_INVOKABLE void toggleFavorite(const QString &id);
 Q_INVOKABLE void move(const QString &id,int delta);
 Q_INVOKABLE void moveBefore(const QString &id,const QString &beforeId);
 Q_INVOKABLE void setInPlaylist(const QString &id,bool included);
 Q_INVOKABLE void reset();
signals:
 void playlistsChanged();
 void playbackQueueChanged();
 void activePlaylistChanged();
 void playlistImported(int count,int missing,int skipped,const QString &error);
 void changed();
 void scanningChanged();
 void metadataProgressChanged();
 void storageChanged();
 void foldersChanged();
private:
 void capturePlaylist();
 void restorePlaylists(const QVariantMap &state);
 QVariantMap playlistState();
 QVariantList m_playlists{QVariantMap{{"id","default"},{"name","Playlist"},{"tracks",QStringList{}}}};
 QString m_activePlaylist="default";
 bool m_detachedPlayback=false;

 void notifyChanged();
 QStringList orderedPlaylistIds() const;
 void ensureArtistIndex() const;
 mutable bool m_artistIndexDirty=true;
 mutable QVariantList m_artistEntries;
 mutable QHash<QString,QStringList> m_artistTracks;
 QStringList m_orderedPlaylistIds;
 void applyMetadataBatch(const QVariantList &batch);
 QString importFiles(const QVariantList &files,bool includeInPlaylist);
 void readMetadata(const QList<QUrl> &files);
 void persist();
 void flushPersist();
 QString importPrepared(const QVariantList &records,bool includeInPlaylist);
 void deliverRecords(const QVariantList &records,bool includeInPlaylist);
 void scanFolder(const QString &path,bool includeInPlaylist);
 void nextScan();
 QTimer m_saveTimer;
 QSemaphore m_scanCredits{2};
 mutable bool m_cacheDirty=true;
 mutable QVariantList m_cachedTracks;
 mutable QHash<QString,QVariant> m_byId;
 mutable QSet<QString> m_playlistIds;
 bool m_metadataPaused=false;
 QThread *m_scanner=nullptr;
 MetadataReader *m_reader=nullptr;
 LibraryStore *m_store=nullptr;
 int m_metadataPending=0;
 bool m_demo,m_ready=true,m_saving=false,m_storeUsable=false;
 quint64 m_revision=0;
 QString m_storageError;
 QStringList m_folders,m_scanQueue;
 QSet<QUrl> m_pendingSources;
 QVariantList m_tracks;
 QSet<QString> m_favorites;
};
