#pragma once
#include <QAbstractListModel>
#include <QPointer>
#include <QHash>
#include "Catalog.h"
// A session view of the canonical playback order. It never selects/reorders audio.
class SessionQueue : public QAbstractListModel {
 Q_OBJECT
 Q_PROPERTY(Catalog* catalogSource READ catalogSource WRITE setCatalogSource NOTIFY catalogSourceChanged)
 Q_PROPERTY(int count READ count NOTIFY countChanged)
 Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
public:
 explicit SessionQueue(QObject *parent=nullptr):QAbstractListModel(parent){}
 Catalog *catalogSource()const{return m_catalog;}
 void setCatalogSource(Catalog* source);
 int rowCount(const QModelIndex &parent=QModelIndex())const override{return parent.isValid()?0:m_shown;}
 QVariant data(const QModelIndex &index,int role)const override;
 QHash<int,QByteArray> roleNames()const override{return {{Qt::UserRole+1,"trackData"},{Qt::UserRole+2,"ordinal"}};}
 int count()const{return m_shown;}
 int currentIndex()const{return m_current;}
 Q_INVOKABLE QVariantMap trackAt(int row)const;
 Q_INVOKABLE void clear();
 Q_INVOKABLE void resetFrom(const QString &id,const QStringList &order);
 Q_INVOKABLE void visit(const QString &id,const QStringList &order);
 Q_INVOKABLE void reconcile(const QString &id,const QStringList &order);
signals:
 void catalogSourceChanged();void countChanged();void currentIndexChanged();
private:
 void rebuildPositions();void reveal(int current);
 QPointer<Catalog> m_catalog;
 QStringList m_order;
 QHash<QString,int> m_positions;
 int m_shown=0,m_current=-1,m_reached=-1;
};
