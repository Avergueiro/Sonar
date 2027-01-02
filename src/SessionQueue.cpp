#include "SessionQueue.h"
#include <QSet>
#include <algorithm>
void SessionQueue::setCatalogSource(Catalog *source){
 if(m_catalog==source)return;
 if(m_catalog)disconnect(m_catalog,nullptr,this,nullptr);
 m_catalog=source;
 if(source)connect(source,&Catalog::changed,this,[this]{if(m_shown)emit dataChanged(index(0),index(m_shown-1),{Qt::UserRole+1});});
 emit catalogSourceChanged();
}
QVariantMap SessionQueue::trackAt(int row)const{
 if(row<0||row>=m_shown)return {};
 auto result=m_catalog?m_catalog->trackById(m_order[row]):QVariantMap();
 if(result.isEmpty())return {{"id",m_order[row]},{"title",QStringLiteral("Arquivo indisponível")},{"missing",true}};
 return result;
}
QVariant SessionQueue::data(const QModelIndex &item,int role)const{
 if(!item.isValid()||item.row()<0||item.row()>=m_shown)return {};
 if(role==Qt::UserRole+1)return trackAt(item.row());
 if(role==Qt::UserRole+2)return item.row()+1;
 return {};
}
void SessionQueue::rebuildPositions(){m_positions.clear();for(int i=0;i<m_order.size();++i)m_positions.insert(m_order[i],i);}
void SessionQueue::clear(){beginResetModel();m_order.clear();m_positions.clear();m_shown=0;m_current=-1;m_reached=-1;endResetModel();emit countChanged();emit currentIndexChanged();}
void SessionQueue::resetFrom(const QString &id,const QStringList &order){
 if(id.isEmpty()){clear();return;}
 beginResetModel();m_order={id};QSet<QString> seen{id};const int start=order.indexOf(id);
 for(int i=std::max(0,start+1);i<order.size();++i)if(!order[i].isEmpty()&&!seen.contains(order[i])){m_order.append(order[i]);seen.insert(order[i]);}
 rebuildPositions();m_shown=std::min(11,int(m_order.size()));m_current=0;m_reached=0;endResetModel();emit countChanged();emit currentIndexChanged();
}
void SessionQueue::reveal(int current){
 m_reached=std::max(m_reached,current);
 const int target=std::min(int(m_order.size()),std::max(m_shown,current+11));
 if(target>m_shown){beginInsertRows({},m_shown,target-1);m_shown=target;endInsertRows();emit countChanged();}
 if(m_current!=current){m_current=current;emit currentIndexChanged();}
}
void SessionQueue::visit(const QString &id,const QStringList &order){
 if(id.isEmpty())return;
 if(m_order.isEmpty()){resetFrom(id,order);return;}
 if(!m_positions.contains(id)){
  // Keep the exposed session, then append the newly reached track and its future.
  // Do not reveal an entire unseen tail just to handle a backwards/repeat jump.
  beginResetModel();m_order=m_order.mid(0,m_shown);rebuildPositions();
  const int cursor=m_order.size();m_order.append(id);QSet<QString> seen(m_order.begin(),m_order.end());
  const int at=order.indexOf(id);
  for(int i=std::max(0,at+1);i<order.size();++i)if(!seen.contains(order[i])){m_order.append(order[i]);seen.insert(order[i]);}
  rebuildPositions();m_current=cursor;m_reached=cursor;m_shown=std::min(int(m_order.size()),cursor+11);endResetModel();emit countChanged();emit currentIndexChanged();return;
 }
 reveal(m_positions.value(id));
}
void SessionQueue::reconcile(const QString &id,const QStringList &order){
 if(m_order.isEmpty()||!m_positions.contains(id))return;
 const int cursor=m_positions.value(id),at=order.indexOf(id);if(at<0)return;
 QStringList next=m_order.mid(0,std::max(cursor,m_reached)+1);QSet<QString> seen(next.begin(),next.end());
 for(int i=at+1;i<order.size();++i)if(!seen.contains(order[i])){next.append(order[i]);seen.insert(order[i]);}
 if(next==m_order)return;
 beginResetModel();m_order=next;rebuildPositions();m_shown=std::min(int(m_order.size()),std::max(m_shown,cursor+11));m_current=cursor;endResetModel();emit countChanged();emit currentIndexChanged();
}
