import QtQuick

Item {
 id: sceneHost
 required property var api
 required property var player
 property var definition: null
 property var registry: ({})
 property int registryRevision:0
 property var rootItem: null
 property string stateName: ""
 property string error: ""
 property var transitionGeometry:null
 property var transitionFrom:null
 property real transitionProgress:1
 readonly property bool animating:transitionGeometry!==null
 readonly property var currentState:definition?(definition.states[stateName]||definition.states[Object.keys(definition.states)[0]]):({width:1,height:1,nodes:{},mask:""})
 readonly property var viewport:transitionGeometry||currentState
 readonly property var windowSize:({width:viewport.width,height:viewport.height})
 readonly property string windowMask:viewport.mask||""
 signal geometryChanged()
 signal originShift(real deltaX, real deltaY)
 objectName:"wmpSceneHost"
 property var nodeComponent:null

 function rebuild() {
  drawerAnimation.stop();transitionGeometry=null;transitionFrom=null;transitionProgress=1
  if(rootItem){rootItem.visible=false;rootItem.destroy();rootItem=null}
  registry=({});error=""
  if(!definition)return
  stateName=Object.keys(definition.states)[0]
  if(!nodeComponent)nodeComponent=Qt.createComponent("WmpSceneNode.qml")
  if(nodeComponent.status!==Component.Ready){error=nodeComponent.errorString();return}
  let entries={}
  function mount(model,parent){
   let item=nodeComponent.createObject(parent,{node:model,sceneHost:sceneHost})
   if(!item)throw new Error("Cannot create node "+model.id)
   if(parent===stage)rootItem=item
   entries[model.id]=item
   for(let child of model.children||[])mount(child,item)
   return item
  }
  try {rootItem=mount(definition.scene,stage);entries.view=rootItem;registry=entries;registryRevision++}
  catch(exception){error=String(exception);if(rootItem){rootItem.visible=false;rootItem.destroy();rootItem=null}registry=({})}
  geometryChanged()
 }
 onDefinitionChanged:Qt.callLater(rebuild)
 Component.onCompleted:Qt.callLater(rebuild)
 onStateNameChanged:geometryChanged()

 function arithmetic(expr,scope){
  if(typeof expr==="number")return expr
  // QML var values may expose a QVariantList sequence rather than a JS Array.
  if(!expr||typeof expr!=="object"||expr.length===undefined)return 0
  if(expr[0]==="ref"){
   let target=expr[1]==="$self"?registry[scope.id]:registry[expr[1]]
   if(!target)return 0
   return expr[2]==="left"?target.x:expr[2]==="top"?target.y:expr[2]==="width"?target.width:target.height
  }
  let a=arithmetic(expr[1],scope),b=arithmetic(expr[2],scope)
  return expr[0]==="+"?a+b:expr[0]==="-"?a-b:expr[0]==="*"?a*b:b!==0?a/b:0
 }
 function geometry(model,field){
  let generation=registryRevision
  if(definition&&model.id===definition.scene.id&&(field==="width"||field==="height"))return viewport[field==="width"?"sceneWidth":"sceneHeight"]||viewport[field]
  let overrides=(currentState.nodes||{})[model.id]||{}
  let result=arithmetic(overrides[field]!==undefined?overrides[field]:model.layout[field],model)
  if(animating&&(field==="left"||field==="top")){
   let old=(transitionFrom.nodes||{})[model.id]||{}
   if(typeof old[field]==="number"&&typeof overrides[field]==="number")result=old[field]+(overrides[field]-old[field])*transitionProgress
  }
  return isFinite(result)?result:0
 }
 function nodeVisible(model){
  let overrides=(currentState.nodes||{})[model.id]||{}
  if(animating){let old=(transitionFrom.nodes||{})[model.id]||{};if(old.visible===true)return true}
  return overrides.visible!==undefined?overrides.visible:api.binding(model.visibleBinding,true)
 }
 function nodeProperty(model,field){
  let overrides=(currentState.nodes||{})[model.id]||{}
  return overrides[field]!==undefined?overrides[field]:model[field]
 }
 function changeState(name){
  if(animating||!definition.states[name])return false
  let oldX=viewport.originX||0,oldY=viewport.originY||0
  let transition=player.reducedMotion?null:(definition.transitions||{})[stateName+"->"+name]
  if(transition){transitionFrom=currentState;transitionProgress=0;transitionGeometry=transition}
  stateName=name
  originShift((viewport.originX||0)-oldX,(viewport.originY||0)-oldY)
  if(transition)drawerAnimation.start()
  return true
 }
 function finishTransition(){
  let oldX=viewport.originX||0,oldY=viewport.originY||0
  transitionGeometry=null;transitionFrom=null;transitionProgress=1
  originShift((viewport.originX||0)-oldX,(viewport.originY||0)-oldY)
  geometryChanged()
 }
 NumberAnimation {id:drawerAnimation;target:sceneHost;property:"transitionProgress";from:0;to:1;duration:sceneHost.definition?sceneHost.definition.transitionDuration||220:220;easing.type:Easing.InOutCubic;onFinished:sceneHost.finishTransition()}
 function dispatch(event){
  if(!event)return false
  if(event.steps){for(let step of event.steps)if(!dispatch(step))return false;return true}
  if(event.whenFlag)return dispatch(Array.from(currentState.flags||[]).includes(event.whenFlag)?event.then:event.else)
  if(event.setVariant||event.toggleVariant){
   let change=event.setVariant||event.toggleVariant,variants=Object.assign({},currentState.variants||{})
   variants[change.key]=change.values&&change.values[variants[change.key]]!==undefined?change.values[variants[change.key]]:event.toggleVariant&&variants[change.key]===change.value?change.fallback:change.value
   for(let name of Object.keys(definition.states)){
    let candidate=definition.states[name].variants||{}
    if(Object.keys(variants).every(key=>variants[key]===candidate[key]))return changeState(name)
   }
   return false
  }
  if(event.whenState)return dispatch(stateName===event.whenState?event.then:event.else)
  if(event.state)return changeState(event.state)
  if(event.toggle)return changeState(stateName===event.toggle[0]?event.toggle[1]:event.toggle[0])
  if(event.toggleFlag){
   let flags=Array.from(currentState.flags||[]),index=flags.indexOf(event.toggleFlag)
   if(index<0)flags.push(event.toggleFlag);else flags.splice(index,1)
   flags.sort()
   for(let name of Object.keys(definition.states))if(Array.from(definition.states[name].flags||[]).sort().join(",")===flags.join(","))return changeState(name)
   return false
  }
  return api.execute(event.command,event.value)
 }
 function contains(item,point){
  if(item.node.hitMask&&!desktop.skinControlContains(item.node.hitMask,Qt.point(point.x/item.width,point.y/item.height)))return false
  for(let parent=item;parent&&parent!==stage;parent=parent.parent){
   if(parent.node&&parent.node.clipImage){
    let local=parent.mapFromItem(item,point.x,point.y)
    if(!desktop.skinControlContains(parent.node.clipImage,Qt.point(local.x/parent.width,local.y/parent.height)))return false
   }
  }
  return point.x>=0&&point.y>=0&&point.x<item.width&&point.y<item.height
 }
 Item {
  id:stage;objectName:"wmpSceneStage";width:sceneHost.windowSize.width;height:sceneHost.windowSize.height
  scale:sceneHost.width/Math.max(1,width);transformOrigin:Item.TopLeft
  x:-(sceneHost.viewport.originX||0)*scale;y:-(sceneHost.viewport.originY||0)*scale
  MouseArea {anchors.fill:parent;z:-1000000;onPressed:sceneHost.player.startSystemMove()}
 }
}
