-- [brshop] buy station list empty in Resurgence (Rebirth, resurgence_mgl): the touch shop (brtouchplunderbox) asks
-- BR_MOBILE_ARMORY_KIOSK.GetKioskItemsListOrdered for tab 0 only and sets includeAllTabs only for vanilla / mini_mgl / DMZ;
-- no buy station item has tabNum 0, so the list stayed empty. Empty result -> ask again with every tab of the station.
-- Runs every tick (the in-game UI loads / reloads the table), installs once per table.
do local K=rawget(_G,"BR_MOBILE_ARMORY_KIOSK")
 if type(K)=="table" and type(K.GetKioskItemsListOrdered)=="function" and not rawget(K,"wzmShopWrapped") then
  local orig=K.GetKioskItemsListOrdered
  K.wzmShopWrapped=true
  K.GetKioskItemsListOrdered=function(c,opts,...)
   local r=orig(c,opts,...)
   if type(opts)=="table" and not opts.includeAllTabs and type(r)=="table" and #r==0 then
    opts.includeAllTabs=true
    local ok,all=pcall(orig,c,opts,...)
    opts.includeAllTabs=false
    if ok and type(all)=="table" then return all end
   end
   return r
  end
 end
end
-- [brshop] prices 30% too low: the touch shop compares the raw open value of the shop with OPEN_MENU_VALUE.FIRE_SALE, but that
-- is a bit number (2), and an ordinary shop opens with the value 2 (bit 1, REGULAR). So every shop showed the fire sale prices
-- while the server took the full ones ("Insufficient funds" in between). Only the touch shop reads the table through
-- BR_MOBILE_ARMORY_KIOSK: it gets a copy whose FIRE_SALE is the real open value, 6 = bit 1 + bit 2. Real sales still show.
-- Checked every tick: a reload of the module puts the shared table back.
do local K,A=rawget(_G,"BR_MOBILE_ARMORY_KIOSK"),rawget(_G,"BR_ARMORY_KIOSK")
 local V=type(K)=="table" and type(A)=="table" and rawget(K,"OPEN_MENU_VALUE")
 if type(V)=="table" and V==rawget(A,"OPEN_MENU_VALUE") and V.FIRE_SALE==2 and V.REGULAR==1 then
  local c={} for k,v in pairs(V) do c[k]=v end
  c.FIRE_SALE=6 K.OPEN_MENU_VALUE=c
 end
end
do local unused=(function()
-- Keep the user's verified manual-fire choice through local profile resets.
-- Stock MobileModelLoadingWidget otherwise exits before subscribing to
-- DataSources.inGame.HUD.isCDNRunning. Enable the real status indicator.
if Dvar then
 local get,set
 for k,v in pairs(Dvar) do
  local key=tostring(k)
  if key:find("9e5be3b4bba4e0e",1,true) then get=v
  elseif key:find("2414681ecab880f",1,true) then set=v end
 end
 if get and set and not get("#x364633f522c2373e2") then set("#x364633f522c2373e2",1) end
end
-- the natives are looked up once per Lua state (a walk over the whole Engine table took ~1 ms of every run, 2026-12-12)
local function native(h)
 local c=rawget(_G,"__wzmNatE") if not c then c={} rawset(_G,"__wzmNatE",c) end
 local f=c[h] if f then return f end
 for k,v in pairs(Engine or {}) do if tostring(k):find(h,1,true) then c[h]=v return v end end
end
local get=native("7b17d94988fd5d0")
if not get then return "Waiting for control profile API" end
if not get("AutoFireAllowsManualFire") then
 native("9694388d6dac134")("AutoFireAllowsManualFire",1)
 native("b81a5136c5503e4")("updategamerprofile 0",0)
end
return "Manual fire enabled="..tostring(get("AutoFireAllowsManualFire"))

end)() end

local builder=rawget(_G,"MenuBuilder")
if not builder or not builder.BuildRegisteredType or not rawget(_G,"OPERATOR") or not OPERATOR.GetAllOperatorsDataTable or not rawget(_G,"FrontEndScene") or not rawget(_G,"PLAYER_DATA") or not PLAYER_DATA.IO or not LUI.primaryRoot then return "waiting-ui-libraries" end
local function native(t,h) for k,v in pairs(t) do if tostring(k):find(h,1,true) then return v end end error("Missing native "..h) end
local lab=rawget(_G,"ProjectWZMLocalCustomization")
if not lab or not lab.autoReady then
 local flow=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
 local initialTop=LUI.FlowManager.GetStackTop(flow)
 if not initialTop or initialTop.name~="MainMenuMobile" then return "waiting-mobile-boot" end
 if not rawget(_G,"ProjectWZMSetLocalMode") then
do local unused=(function()
-- Run only the original local-play dvar setup, without navigating menus.
MenuBuilder.LoadFile("mainmenuoffline")
local module=package.loaded["ui.generated.menus.mainmenuoffline"]
if type(module)~="table" then error("Original offline menu module unavailable") end
local _,post=debug.getupvalue(module.MainMenuOffline,1)
local _,localPlay=debug.getupvalue(post,2)
local _,enterLocal=debug.getupvalue(localPlay,3)
local _,reset=debug.getupvalue(enterLocal,1)
if debug.getinfo(reset,"S").linedefined~=86 then error("Wrong original reset function") end
if not rawget(_G,"ProjectWZMDvarWrites") then
 rawset(_G,"ProjectWZMDvarWrites",{})
 for key,fn in pairs(Dvar) do
  if tostring(key):find("8ea06eedb58d872",1,true) then
   Dvar[key]=function(name,value,...)
    local writes=ProjectWZMDvarWrites
    if #writes<50 then writes[#writes+1]=tostring(name).."="..tostring(value).." "..debug.traceback() end
    return fn(name,value,...)
   end
   break
  end
 end
end
reset()
rawset(_G,"ProjectWZMSetLocalMode",reset)
return "Original offline dvar setup applied without navigation"

end)() end

 end
 -- A delayed stock party/config callback can change the stats source after
 -- initial mode setup. Reassert it only during local lobby initialization.
 if native(Engine,"dabaa414ed6aabd")(0)~=CoD.StatsSource.OFFLINE then
  ProjectWZMSetLocalMode()
 end
 if not native(Engine,"9258f49f515f97b")() then
do local unused=(function()
local module=package.loaded["ui.utils.mp.FenceMP"]
if not module then error("Original MP fence module unavailable") end
local fence=rawget(_G,"ProjectWZMMPFence")
if not fence then
 fence=module.FenceMP.new()
 rawset(_G,"ProjectWZMMPFence",fence)
 fence:Start(fence._gameModeKey)
end
fence:UpdateState()
return "Original MP fence: state="..tostring(fence._state).." mode="..tostring(fence._gameModeKey).." verify="..tostring(fence._shouldVerifyGameMode)

end)() end

  return "waiting-mp-assets"
 end
 native(Fences,"5d874d3bfe6fcb3")(0,"PLAYERSTATS_OFFLINE")
do local unused=(function()
-- Initialize only the isolated lab's offline stats using its own reset path.
local function native(t,hash)
 for k,v in pairs(t) do if tostring(k):find(hash,1,true) then return v end end
 error("Missing native function "..hash)
end
if native(Engine,"dabaa414ed6aabd")(0)~=CoD.StatsSource.OFFLINE then error("Offline source required") end
if not native(Fences,"205dedc43301538")(0,CoD.StatsSource.OFFLINE) then return "No local reset requested" end
native(Fences,"882c95f1b7be433")(0,CoD.StatsSource.OFFLINE)
local state=native(Fences,"5d874d3bfe6fcb3")(0,"PLAYERSTATS_OFFLINE")
return "Original offline stats reset invoked; fence state="..tostring(state)

end)() end

 if native(Fences,"6c6d08978b8c65")(0,"PLAYERSTATS_OFFLINE")~=LUI.Fence.FenceObjectState.PASSING then return "waiting-local-stats" end
do local unused=(function()
-- Diagnostic catalog access for the separate lab's OFFLINE profile only.
-- Catalog presence is not proof that every model/dependency is installed.
local function native(t,h)
 for k,v in pairs(t) do if tostring(k):find(h,1,true) then return v end end
 error("Missing "..h)
end
local stats=native(Engine,"dabaa414ed6aabd")
if stats(0)~=CoD.StatsSource.OFFLINE then error("Offline profile required") end
local previous=rawget(_G,"ProjectWZMLocalCustomization")
if previous and previous.activeOperatorUnlocked==OPERATOR.IsUnlocked then return "Local customization already configured" end
local lab={operators={},skins={},originals={}}
rawset(_G,"ProjectWZMLocalCustomization",lab)
local rows=native(StringTable,"fd4e49a34dd43ae")
for _,entry in ipairs({{CSV.operators,lab.operators},{CSV.operatorSkins,lab.skins}}) do
 for i=0,rows(entry[1].file)-1 do
  local row=CSV.ReadRow(entry[1],i)
  if row and row.ref and row.ref~="" then entry[2][row.ref]=row end
 end
end
local function offline(controller) return controller==0 and stats(controller)==CoD.StatsSource.OFFLINE end
-- New-item badges require the unavailable online inventory. The original UI
-- already has a supported disabled path for these optional indicators.
lab.originals.breadcrumbsEnabled=CONDITIONS.IsMobileBreadcrumbsEnabled
CONDITIONS.IsMobileBreadcrumbsEnabled=function() return false end
lab.originals.operatorUnlocked=OPERATOR.IsUnlocked
OPERATOR.IsUnlocked=function(controller,ref,...)
 if offline(controller) and lab.operators[ref] then return true end
 return lab.originals.operatorUnlocked(controller,ref,...)
end
lab.activeOperatorUnlocked=OPERATOR.IsUnlocked
-- Keep the original accessor for the explicit offline-source adapter. Do not
-- change game mode as a side effect of reading an equipment field.
lab.originals.playerDataIO=PLAYER_DATA.IO
lab.originals.lootUnlocked=LOOT.IsUnlocked
LOOT.IsUnlocked=function(controller,kind,ref,...)
 if offline(controller) and ((kind==LOOT.itemTypes.OPERATOR and lab.operators[ref]) or (kind==LOOT.itemTypes.OPERATOR_SKIN and lab.skins[ref])) then return true end
 return lab.originals.lootUnlocked(controller,kind,ref,...)
end
-- The stock selection handlers issue uploadstats even from local menus.
-- Keep local selections local; no upload command is sent by this diagnostic.
for key,fn in pairs(Engine) do
 if tostring(key):find("b81a5136c5503e4",1,true) or tostring(key):find("7c75e608ea39b5c",1,true) then
  lab.originals[tostring(key)]=fn
  Engine[key]=function(command,...)
   if type(command)=="string" and command:lower():match("^%s*uploadstats%s*$") then return end
   return fn(command,...)
  end
 end
end
local n,s=0,0
for _ in pairs(lab.operators) do n=n+1 end
for _ in pairs(lab.skins) do s=s+1 end
return "Local catalog checks configured: "..n.." operators, "..s.." skin rows; model completeness unverified"

end)() end
do local unused=(function()
local lab=rawget(_G,"ProjectWZMLocalCustomization")
if not lab then error("Local customization setup required") end
local original=lab.originals.playerDataIO
local getIO
for k,v in pairs(PlayerData) do if tostring(k):find("8b73907b55c4d71",1,true) then getIO=v end end
if not getIO then error("Native profile IO missing") end
PLAYER_DATA.IO=function(controller,group,mode,source,skipRemap)
 if controller~=0 then return original(controller,group,mode,source,skipRemap) end
 if group==CoD.StatsGroup.Ranked and not CONDITIONS.IsDMZMatch() and not skipRemap then group=PLAYER_DATA.GetBRLeaguePlayStatsGroupIfActive(group) end
 -- Native argument 4 is StatsSource; nil argument 3 preserves the real mode.
 return getIO(controller,group,mode,CoD.StatsSource.OFFLINE)
end
lab.explicitLocalIO=true
OPERATOR.IsUnlocked=function(controller,ref,...)
 if controller==0 and lab.operators[ref] then return true end
 return lab.originals.operatorUnlocked(controller,ref,...)
end
lab.activeOperatorUnlocked=OPERATOR.IsUnlocked
LOOT.IsUnlocked=function(controller,kind,ref,...)
 if controller==0 and ((kind==LOOT.itemTypes.OPERATOR and lab.operators[ref]) or (kind==LOOT.itemTypes.OPERATOR_SKIN and lab.skins[ref])) then return true end
 if lab.weaponItemAvailableForRef and lab.weaponItemAvailableForRef(controller,kind,ref) then return true end
 return lab.originals.lootUnlocked(controller,kind,ref,...)
end
return "Native profile IO explicitly uses the local stats source without changing game mode"

end)() end
do
 local lab=ProjectWZMLocalCustomization
 if not lab.weaponItemAvailableForRef then
  local function isLocalProfile(controller)
   -- The mobile menu can report its online default even when the Lab's
   -- loadout adapter reads and writes the offline profile explicitly.
   return controller==0 and lab.explicitLocalIO==true
  end
  local weaponItemKinds={
   attachment=LOOT.itemTypes.ATTACHMENT,
   camo=LOOT.itemTypes.CAMO,
   gun_screen=LOOT.itemTypes.GUN_SCREEN,
   reticle=LOOT.itemTypes.RETICLE,
   sticker=LOOT.itemTypes.STICKER,
   weapon_charm=LOOT.itemTypes.CHARM,
  }
  local function weaponItemKind(id)
   if type(id)~="number" or id<=0 then return nil end
   local kind=weaponItemKinds[LOOT.GetItemCategoryFromID(id)]
   if kind and LOOT.IsItemAvailableForCurrentProjectFromLootId(id) then return kind end
  end
  local function weaponItemAvailableForRef(controller,kind,ref)
   if not isLocalProfile(controller) or type(ref)~="string" or kind==nil then return false end
   local id=LOOT.GetItemIDFromRef(ref)
   return weaponItemKind(id)==kind
  end
  -- Gear Up's equipment pickers (tactical, lethal: lootType EQUIPMENT; field upgrades: SUPER) list only unlocked loot
  -- items, and the offline profile owns none of them (all 41 equipment / 36 field upgrade items read as locked), so the
  -- pickers opened empty ("NONE"). They are unlocked for the local profile like the weapon items above.
  -- calling cards (playercards): same, all 3069 read as locked, so the Gear Up CALLING CARD picker was empty
  -- emblems: same (2812, all locked)
  -- finishing moves (loot category "executions", LOOT.itemTypes.OPERATOR_EXECUTION = 9): same, all 220 read as locked, so
  -- every operator's FINISH MOVE list showed only the default one unlocked (OPERATOR.GetExecutionsForOperator -> isUnlocked)
  local gearCategories={equipment=true,super=true,playercards=true,emblems=true,executions=true}
  local function gearItem(id)
   if type(id)~="number" or id<=0 then return false end
   return gearCategories[LOOT.GetItemCategoryFromID(id)]==true and LOOT.IsItemAvailableForCurrentProjectFromLootId(id)
  end
  -- Equipping a calling card calls Playercard.<0x95c36be0c34db13f>(controller, cardIndex), which stores it online and
  -- raises DEV ERROR 583 offline (the whole UI resets). For the local profile the index is kept in the Lab table instead
  -- (lab.callingCard; wzmGraphics.lua saves it as [game] calling_card and Gear Up's player card shows it).
  for key,fn in pairs(rawget(_G,"Playercard") or {}) do
   if type(fn)=="function" and tostring(key):find("95c36be0c34db13f",1,true) then
    Playercard[key]=function(controller,index,...)
     if isLocalProfile(controller) then lab.callingCard=tonumber(index) return end
     return fn(controller,index,...)
    end
   end
   -- the emblem: Playercard.<0x7aa5f983f82d45ad>(controller, emblemIndex), same DEV ERROR 583 offline ([game] emblem)
   if type(fn)=="function" and tostring(key):find("7aa5f983f82d45ad",1,true) then
    Playercard[key]=function(controller,index,...)
     if isLocalProfile(controller) then lab.emblem=tonumber(index) return end
     return fn(controller,index,...)
    end
   end
  end
  -- weapon blueprints (loot category "weapon", LOOT.itemTypes.WEAPON = 2: the weapons' variants, refs <weapon>_v<n> /
  -- <weapon>_mgl_v<n>): the offline profile owns none, so all 1968 blueprints of the 138 weapons read as locked and the
  -- game's variant lists showed only the base weapons. Unlocked here: every variant (variantID ~= 0) the game has data
  -- for (WEAPON.allLootMods, filled by WEAPON.PopulateLootMods) that is available for this project, without the
  -- "_dum" placeholders (1949 items). Base weapons stay as they are (their unlocks come from the weapon progression).
  -- [hiddenops] 8 more that 3.10 holds completely (attachments, picture) but marks as not for this project, so no menu of
  -- the game ever lists them: Demon Hunter, Striker (unnamed), The Anarchist, Renetti (unnamed), jp19 (unnamed), Undertow,
  -- Soul Stealer, Nonconformity
  local hiddenBp={[67695]=true,[68446]=true,[67706]=true,[68438]=true,[67704]=true,[68641]=true,[66454]=true,[67708]=true}
  lab.hiddenBlueprints=hiddenBp
  local function blueprintIds()
   if lab.blueprintIds then return lab.blueprintIds end
   -- (the weapon data not there yet: tried again on a later call, at most every 2 s and 30 times; PopulateLootMods takes
   -- ~0.8 s on a slow phone)
   local now=os.time()
   if lab.blueprintNext and now<lab.blueprintNext then return {} end
   lab.blueprintTries=(lab.blueprintTries or 0)+1
   if lab.blueprintTries>30 then return {} end
   lab.blueprintNext=now+2
   if type(WEAPON.allLootMods)~='table' or next(WEAPON.allLootMods)==nil then pcall(WEAPON.PopulateLootMods) end
   local set,n={},0
   for _,list in pairs(type(WEAPON.allLootMods)=='table' and WEAPON.allLootMods or {}) do
    for _,m in ipairs(type(list)=='table' and list or {}) do
     local wd=type(m)=='table' and type(m.weaponData)=='table' and m.weaponData
     local id=wd and tonumber(wd.lootID)
     local v=wd and type(m.variantData)=='table' and tonumber(m.variantData.variantID) or 0
     if id and v~=0 and (wd.isAvailableforProject or hiddenBp[id]) then
      local ref=LOOT.GetItemRefFromID(id)
      if type(ref)=='string' and not ref:find('_dum%d*$') then set[id]=true;n=n+1 end
     end
    end
   end
   if n>0 then lab.blueprintIds=set end
   return set
  end
  lab.blueprintIdSet=blueprintIds
  local function blueprintItem(id)
   return type(id)=='number' and id>0 and LOOT.GetItemCategoryFromID(id)=='weapon' and blueprintIds()[id]==true
  end
  local originalUnlockedWithID=LOOT.IsUnlockedWithID
  LOOT.IsUnlockedWithID=function(controller,id,...)
   if isLocalProfile(controller) and (weaponItemKind(id) or gearItem(id) or blueprintItem(id)) then return true end
   return originalUnlockedWithID(controller,id,...)
  end
  local originalWeaponLevel=PROGRESSION.GetWeaponLevel
  local originalWeaponDisplayLevel=PROGRESSION.GetWeaponDisplayLevel
  local originalWeaponCurrentLevelXP=PROGRESSION.GetWeaponCurrentLevelXP
  local function maxLevelRef(controller,ref)
   if not isLocalProfile(controller) or type(ref)~="string" then return nil end
   local baseRef=ref:gsub("_mp$","")
   if PROGRESSION.GetMaxWeaponLevel(baseRef)>0 then return baseRef end
  end
  PROGRESSION.GetWeaponLevel=function(controller,ref,...)
   local baseRef=maxLevelRef(controller,ref)
   if baseRef then return PROGRESSION.GetMaxWeaponLevel(baseRef) end
   return originalWeaponLevel(controller,ref,...)
  end
  PROGRESSION.GetWeaponDisplayLevel=function(controller,ref,...)
   local baseRef=maxLevelRef(controller,ref)
   if baseRef then return PROGRESSION.GetMaxWeaponDisplayLevel(baseRef) end
   return originalWeaponDisplayLevel(controller,ref,...)
  end
  PROGRESSION.GetWeaponCurrentLevelXP=function(controller,ref,...)
   local baseRef=maxLevelRef(controller,ref)
   if baseRef then return PROGRESSION.GetWeaponMaxLevelXP(controller,baseRef) end
   return originalWeaponCurrentLevelXP(controller,ref,...)
  end
  -- Camos: every camo loot item already reads unlocked above, but the Gunsmith builds its camo lists from the camo script
  -- bundles, and offline CONDITIONS.IsMagellanJupiterEnabled() is nil (its dvar comes from the online config), so
  -- WEAPON.GetCamoBundleReference / GetCamoCategoryBundleReference returned the old IW9 bundles: the MW3 ("jup") weapons had no
  -- WEAPON MASTERY camos at all (SVA 545 CAMOS 0, COMPLETIONIST 0) and the 20 MW3 camo categories were missing. The Mobile
  -- (MGL) bundles hold the IW9 camos too (37 categories instead of 17; mastery camos for 135 instead of 77 weapons).
  if WEAPON.CAMO_SCRIPT_BUNDLE_MGL and WEAPON.CAMO_CATEGORY_SCRIPT_BUNDLE_MGL then
   WEAPON.GetCamoBundleReference=function() return WEAPON.CAMO_SCRIPT_BUNDLE_MGL end
   WEAPON.GetCamoCategoryBundleReference=function() return WEAPON.CAMO_CATEGORY_SCRIPT_BUNDLE_MGL end
  end
  lab.weaponItemAvailableForRef=weaponItemAvailableForRef
 end
end
do local unused=(function()
local lab=ProjectWZMLocalCustomization
if lab.persistence then return end
local store={nodes=setmetatable({},{__mode="k"}),pending={},restoring=false,metas={},restored=0,failed=0}
lab.persistence=store
local allowed={}
for _,name in ipairs({"PrivateLoadouts","WZPrivateLoadouts","RankedLoadouts","WZRankedLoadouts","NonGame"}) do
 if CoD.StatsGroup[name]~=nil then allowed[CoD.StatsGroup[name]]=true end
end
local function quote(s)
 return '"'..s:gsub('[%z\1-\31\\"]',function(c) return string.format('\\u%04x',string.byte(c)) end)..'"'
end
local function scalar(v)
 if type(v)=="string" then return quote(v) end
 if type(v)=="boolean" or type(v)=="number" then return tostring(v) end
 return nil
end
local function record(meta,value)
 if store.restoring or not allowed[meta.group] or not scalar(value) then return end
 local path={}
 for i,k in ipairs(meta.path) do if not scalar(k) then return end;path[i]=scalar(k) end
 if #path==0 then return end
 -- NonGame is restricted to equipment-related fields, not progression data.
 if meta.group==CoD.StatsGroup.NonGame then
  local key=tostring(meta.path[1]):lower()
  if not (key:find("operator") or key:find("loadout") or key:find("customization") or key:find("weapon")) then return end
 end
 store.pending[#store.pending+1]='{"group":'..meta.group..',"mode":'..(scalar(meta.mode) or 'null')..',"path":['..table.concat(path,',')..'],"value":'..scalar(value)..'}'
end
local track
track=function(node,meta)
 if type(node)~="userdata" then return end
 store.nodes[node]=meta
 local mt=debug.getmetatable(node)
 if type(mt)~="table" then error("Equipment userdata has no metatable") end
 if store.metas[mt] then return end
 local original=mt.__index
 if type(original)~="function" and type(original)~="table" then return end
 store.metas[mt]=original
 mt.__index=function(self,key)
  local value
  if type(original)=="function" then value=original(self,key) else value=original[key] end
  local info=store.nodes[self]
  if info then
   if key=="set" and type(value)=="function" then
    return function(target,newValue,...)
     local result=value(target,newValue,...)
     if result~=false then record(info,newValue) end
     return result
    end
   elseif type(value)=="userdata" and (type(key)=="string" or type(key)=="number") then
    local path={};for i,k in ipairs(info.path) do path[i]=k end;path[#path+1]=key
    track(value,{group=info.group,mode=info.mode,path=path})
   end
  end
  return value
 end
end
local originalIO=PLAYER_DATA.IO
PLAYER_DATA.IO=function(controller,group,mode,...)
 local node=originalIO(controller,group,mode,...)
 if controller==0 and allowed[group] and node then track(node,{group=group,mode=mode,path={}}) end
 return node
end
store.restoring=true
for _,op in ipairs(rawget(_G,"ProjectWZMSavedEquipment") or {}) do
 if allowed[op.group] then
  local ok=pcall(function()
   local node=PLAYER_DATA.IO(0,op.group,op.mode)
   for _,key in ipairs(op.path) do node=node[key] end
   node:set(op.value)
   if node:get()~=op.value then error("Equipment restore verification failed") end
  end)
  if ok then store.restored=store.restored+1 else store.failed=store.failed+1 end
 end
end
store.restoring=false
-- Prime the userdata metatable even when the saved profile is empty.
PLAYER_DATA.IO(0,LOADOUT.GetLoadoutStatsGroup())
store.drain=function()
 if #store.pending==0 then return nil end
 local result='equipment-save:['..table.concat(store.pending,',')..']'
 store.pending={}
 return result
end
lab.persistenceProbe="restored="..store.restored..";failed="..store.failed
return lab.persistenceProbe

end)() end
do local unused=(function()
local lab=rawget(_G,"ProjectWZMLocalCustomization")
if not lab then error("Local profile configuration required") end
local original=CLIENTCHARACTER.InvalidatePlayerCustomizationVersion
if lab.previewWrapper==original then return "Preview refresh already guarded" end
lab.previewWrapper=function(controller,...)
 if controller~=0 then return original(controller,...) end
 -- There is no online party in the isolated profile. The original routine
 -- concatenates each party's localPlayerModelIndex unconditionally, even when
 -- the 3D scene is ready but that party data source has no local member.
 for _,path in ipairs({Lobby.AllMembersPath,Lobby.SquadMembersPath}) do
  local index=CLIENTCHARACTER.GetLocalPlayerCharacterIndex(controller,path)
  if type(index)=="number" then
   LUI.DataSourceInGlobalModel.new(path.."."..index..".clientCharacterCustomizationVersion"):SetValue(controller,-1)
  end
 end
 -- Refresh the actual solo character when the owning menu regains focus.
 lab.pendingPreviewRefresh=true
end
CLIENTCHARACTER.InvalidatePlayerCustomizationVersion=lab.previewWrapper
return "Solo refresh tolerates absent online party indices; lobby refresh queued"

end)() end
do local unused=(function()
-- Original generated UI with a local post-load handler, reapplied on lazy reload.
local lab=rawget(_G,"ProjectWZMLocalMenu")
if not lab or lab.build~=MenuBuilder.BuildRegisteredType then
 lab={originalLoadFile=MenuBuilder.LoadFile,patched={},build=MenuBuilder.BuildRegisteredType}
 rawset(_G,"ProjectWZMLocalMenu",lab)
 local _,constructors=debug.getupvalue(MenuBuilder.BuildRegisteredType,1)
 lab.prepare=function()
  local constructor=constructors.mainmenumobile
  if type(constructor)~="function" then error("Mobile constructor missing") end
  if not lab.patched[constructor] then
   if debug.getinfo(constructor,"S").linedefined~=685 then error("Unexpected build constructor") end
   local _,post=debug.getupvalue(constructor,2)
   if type(post)~="function" or debug.getinfo(post,"S").linedefined~=345 then error("Unexpected post-load") end
   lab.patched[constructor]=post
   debug.setupvalue(constructor,2,function(menu,controller,options)
    menu._controllerIndex=controller
    lab.menu=menu
   end)
  end
  -- FlowManager treats nil as an unfenced local menu. An empty group still
  -- creates an uninitialized FenceGroup and can fail when restoring the menu.
  FenceGroups.MainMenuMobile=nil
 end
 MenuBuilder.LoadFile=function(name,...)
  local result=lab.originalLoadFile(name,...)
  if type(name)=="string" and name:lower()=="mainmenumobile" then lab.prepare() end
  return result
 end
end
MenuBuilder.LoadFile("mainmenumobile")
lab.prepare()
if not DataSources.frontEnd.lobby.isMatchMaking then InitLobbyDataSources() end
for _,name in ipairs({"IsFTUEMobileEnabled","IsFTUEMobileFrontEndEnabled"}) do
 CONDITIONS[name]=function() return false end
end
local manager=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
for _,menu in ipairs(manager.menuInfoStack) do
 if menu.name=="MainMenuMobile" and menu.fenceGroup then
  local group=menu.fenceGroup
  rawset(group,"Frame",function(self) self._state=LUI.FenceGroup.STATE.pass end)
  rawset(group,"Passes",function(self) return true end)
  -- Offline port: back from a match the boot fences pass at once, so the online-services fence opens its
  -- "Signing into online platform" popup before this patch lands, and nothing ever closes it. Close any wait
  -- popup a fence of this group opened and drop the active fence.
  for _,f in ipairs(group._fences or {}) do
   if type(f)=="table" and f._openedWaitPopup then
    LUI.FlowManager.RequestLeaveMenuByName(f._openedWaitPopup)
    f._openedWaitPopup=nil
   end
  end
  group._activeFenceIndex=nil
 end
end
return "Original mobile UI prepared; local handler will be reapplied on lazy reload"

end)() end
do local unused=(function()
local lab=rawget(_G,"ProjectWZMLocalCustomization")
if not lab then error("Local customization required") end
if lab.gearUpPrepared then return "Local Gear Up already prepared" end
local _,constructors=debug.getupvalue(MenuBuilder.BuildRegisteredType,1)
local patched={}
local function prepare()
 local constructor=constructors.mobilecustomizationhub
 if type(constructor)~="function" or patched[constructor] then return end
 local _,post=debug.getupvalue(constructor,1)
 if type(post)~="function" or debug.getinfo(post,"S").linedefined~=349 then error("Unexpected Gear Up post-load") end
 local _,playerCard=debug.getupvalue(post,4)
 if type(playerCard)~="function" or debug.getinfo(playerCard,"S").linedefined~=175 then error("Unexpected player-card initializer") end
 patched[constructor]=playerCard
 -- The isolated profile has no online Social entry. Use a neutral local card
 -- instead of allowing the stock invalid-entry check to navigate back.
 debug.setupvalue(post,4,function(menu,controller)
  if controller~=0 then return playerCard(menu,controller) end
  menu._playerData={isValidEntry=true,emblemIndex=tonumber(lab.emblem) or 0,background=0,cardIndex=tonumber(lab.callingCard) or 0}
 end)
end
local original=MenuBuilder.LoadFile
MenuBuilder.LoadFile=function(name,...)
 local result=original(name,...)
 if type(name)=="string" and name:lower()=="mobilecustomizationhub" then prepare() end
 return result
end
MenuBuilder.LoadFile("mobilecustomizationhub")
prepare()
lab.gearUpPrepared=true
return "Gear Up uses a neutral local player card; native loadouts and operator handlers preserved"

end)() end

 FrontEndScene.SetGameModeLobbyScene()
 native(Fences,"5d874d3bfe6fcb3")(0,"CLIENT_CONNECT")
 ProjectWZMLocalCustomization.autoReady=true
end

local lab=rawget(_G,"ProjectWZMLocalCustomization")
-- Restore the asset initialization from the original MainMenuMobile post-load.
-- Run once per Lua session; do not restart prefetch on every bridge tick.
-- Leave the engine's transient loading pauses and storage limits intact.
if lab and lab.autoReady and not lab.streamingInitialized then
 native(Streaming,"6e493c1b436663f6")(true)
 native(DownloadManager,"a8afce13fe619f24")()
 native(Prefetch,"9b55c27cd76b4eea")("mainHub")
 native(CDNI,"6dd5cbe52b548a7e")()
 lab.streamingInitialized=true
end
-- Local map selection. Optional maps download only after explicit selection.
do local unused=(function()
-- Only maps whose zone files were found ready in the active 3.10 manifest.
-- Old desktop map-list entries are not valid mobile content references.
rawset(_G,'ProjectWZMMPMaps',{
 {ref='mp_mgl_hardhat',name='HARDHAT'},
 {ref='mp_mgl_rust',name='RUST'},
 {ref='mp_mgl_slaughterhouse',name='MEAT'},
 {ref='mp_mgl_crash2',name='CRASH'}
})
-- Maps converted from 2.11.3 (2026-12-08): listed when their zones are installed in files/zone (the runtime checks and
-- puts the found refs in ProjectWZMOldMapsFound in front of this script)
do local names={mp_mgl_catedral='CATEDRAL',mp_mgl_luxury='LUXURY',mp_scrapyard_mobile='SCRAPYARD',
                mp_mgl_shipment_iw9='SHIPMENT',mp_shoothouse2_mobile='SHOOT HOUSE',
                mp_mgl_favela_alt='BITVELA'}   -- Bitvela: the pixel-art Favela of 3.9.0
 local mp=ProjectWZMMPMaps
 -- [season] 24 December to 5 January (the runtime says so, once per start): the winter edition is NUKETOWN and the normal one is not
 -- offered; it goes to the hidden maps, so that the lobby of a host who has it still finds its real map.
 local xmas=false if rawget(_G,'ProjectWZMWinterSeason') then for _,ref in ipairs(rawget(_G,'ProjectWZMOldMapsFound') or {}) do if ref=='mp_mgl_nuketown_winter' then xmas=true end end end
 rawset(_G,'ProjectWZMNukeWinter',xmas)
 for _,ref in ipairs(rawget(_G,'ProjectWZMOldMapsFound') or {}) do
  if names[ref] then mp[#mp+1]={ref=ref,name=names[ref]} end
  -- [nktown] Nuketown (converted from 4.0.0, 2026-12-13, development): runs as Hardhat with the map zone swapped by the
  -- runtime (Lab locale 201; the game's locale stays 0). Listed when files/zone has mp_mgl_nuketown.ff and its pack.
  -- [nktown] Grind left out: Nuketown has no grind banks and the server crashed ~2 min into a Grind match (2026-12-15)
  if ref=='mp_mgl_nuketown' and not xmas then mp[#mp+1]={ref=ref,name='NUKETOWN',map='mp_mgl_hardhat',locale=201,nomodes={grind=true}} end
  -- [winter] our own winter edition of it (snow, daylight, lights): the same start with Lab locale 202 and its own map zone
  if ref=='mp_mgl_nuketown_winter' then mp[#mp+1]={ref=ref,name=xmas and 'NUKETOWN' or 'NUKETOWN WINTER',map='mp_mgl_hardhat',locale=202,nomodes={grind=true}} end
 end
end
-- [poi] Verdansk POI maps (2026-12-10): multiplayer inside one area of Verdansk, as WZM's limited release had them.
-- map = the zone actually loaded, locale = the game's area (script dvar 06beec004cdf37c0, getlocaleid(): spawns,
-- out-of-bounds and objectives of that area; sent to the runtime on the start line). Locale 11 = Boneyard (tested: its
-- own TDM spawns in the scrapyard). The Verdansk map script (2d2d6b1cd35470e5) maps locale 11/12/13 to
-- scrapyard / tvstation / supercenter (submap minimap, POI blockers). Needs the Verdansk download like Battle Royale.
-- [poihide] BONEYARD, TV STATION and SUPERSTORE are out of the map choice for now (2026-12-22): SHOW=true brings them back. They
-- stay in ProjectWZMHiddenMaps, so that a lobby of a version that still offers them finds the real map.
-- [poinomodes] Storage Town and Vacant run with the game's locale 0: the mode scripts take the objectives of the whole city, none
-- is in the area (checked 2026-12-22), and Hardpoint, with no zone at all, never ends its search and hangs the match.
-- [poistable] STORAGE TOWN and VACANT only in a build of the beta channel (the runtime says so in front of this script); a stable one
-- keeps them in ProjectWZMHiddenMaps too (Luka 2026-12-17: no new maps in stable without a word). To bring them into stable: POI=mp.
do local mp,SHOW=ProjectWZMMPMaps,false
 local hidden={} rawset(_G,'ProjectWZMHiddenMaps',hidden)
 if rawget(_G,'ProjectWZMNukeWinter') then hidden[#hidden+1]={ref='mp_mgl_nuketown',name='NUKETOWN',map='mp_mgl_hardhat',locale=201,nomodes={grind=true}} end   -- [season]
 local own=SHOW and mp or hidden
 local POI=rawget(_G,'ProjectWZMBetaBuild')==true and mp or hidden
 local nogoal={dom=true,koth=true,sd=true,hq=true,control=true,ctf=true,grind=true}
 own[#own+1]={ref='mp_mgl_verdansk_boneyard',name='BONEYARD',map='mp_mgl_verdansk',locale=11}
 own[#own+1]={ref='mp_mgl_verdansk_tvstation',name='TV STATION',map='mp_mgl_verdansk',locale=12}
 own[#own+1]={ref='mp_mgl_verdansk_superstore',name='SUPERSTORE',map='mp_mgl_verdansk',locale=13,nomodes={koth=true}}
 POI[#POI+1]={ref='mp_mgl_verdansk_storagetown',name='STORAGE TOWN',map='mp_mgl_verdansk',locale=101,nomodes=nogoal}   -- Lab area (runtime [poispawn]), game locale 0
 POI[#POI+1]={ref='mp_mgl_verdansk_vacant',name='VACANT',map='mp_mgl_verdansk',locale=102,nomodes=nogoal}   -- Lab area in the Port (MW2019 Vacant), game locale 0
end
-- [nktown] modes a map entry does not offer (entry field nomodes = {ref=true}); used by both SELECT MODE pages and the start
rawset(_G,'ProjectWZMModeOK',function(mapRef,modeRef)
 for _,m in ipairs(ProjectWZMMPMaps or {}) do if m.ref==mapRef and m.nomodes and m.nomodes[modeRef] then return false end end
 -- [moremodes] test = not proven yet: only with rawset(_G,'ProjectWZMMoreModes',true); only = the maps with its objectives
 for _,m in ipairs(ProjectWZMMPModes or {}) do if m.ref==modeRef then
  if m.test and rawget(_G,'ProjectWZMMoreModes')~=true then return false end
  if m.dev and rawget(_G,m.dev)~=true then return false end   -- [zrounds] dev flag of its own
  if m.only and not m.only[mapRef] then return false end
 end end
 return true
end)
rawset(_G,'ProjectWZMRealMap',function(ref)
 for _,m in ipairs(ProjectWZMMPMaps or {}) do if m.ref==ref and m.map then return m.map,m.locale end end
 for _,m in ipairs(rawget(_G,'ProjectWZMHiddenMaps') or {}) do if m.ref==ref then return m.map,m.locale end end   -- [poihide]
 return ref,nil
end)
-- Offline port: all modes below were tested to load and run with bots on Meat (2026-11-30); ffa = no teams
rawset(_G,'ProjectWZMMPModes',{
 {ref='war',name='TEAM DEATHMATCH'},
 {ref='dom',name='DOMINATION'},
 {ref='koth',name='HARDPOINT'},
 {ref='conf',name='KILL CONFIRMED'},
 {ref='dm',name='FREE-FOR-ALL',ffa=true},
 {ref='sd',name='SEARCH & DESTROY'},
 {ref='gun',name='GUN GAME',ffa=true},
 {ref='infect',name='INFECTED'},
 {ref='arena',name='GUNFIGHT'},
 {ref='ctf',name='CAPTURE THE FLAG'},
 {ref='grind',name='GRIND'},
 {ref='hq',name='HEADQUARTERS'},
 {ref='control',name='CONTROL'},
 {ref='bitparty',name='BIT PARTY',base='war'},   -- [bitparty] the game's own big-head mode: TDM plus a script dvar (main.c)
 -- [moremodes] modes 3.10 still carries complete but never offered on mobile (2026-12-16). Their objectives are on the
 -- multiplayer maps (Frontline's only on the four of 3.10 itself)
 {ref='dd',name='DEMOLITION',test=true},
 {ref='cyber',name='CYBER ATTACK',test=true},
 {ref='grnd',name='DROP ZONE',test=true},
 {ref='oic',name='ONE IN THE CHAMBER',ffa=true,test=true},
 {ref='havoc',name='HAVOC',test=true},
 {ref='front',name='FRONTLINE',test=true,only={mp_mgl_hardhat=true,mp_mgl_rust=true,mp_mgl_slaughterhouse=true,mp_mgl_crash2=true}},
 {ref='tdef',name='TEAM DEFENDER',test=true},
 {ref='tjugg',name='TEAM JUGGERNAUT',test=true},
 {ref='rugby',name='RUPTURE',test=true},
 {ref='siege',name='SIEGE',test=true},
 {ref='ko',name='KNOCKOUT',test=true},
 {ref='aon',name='ALL OR NOTHING',ffa=true,test=true},
 {ref='bounty',name='BOUNTY',test=true},
 {ref='blitz',name='BLITZ',test=true},
 {ref='vip',name='VIP ESCORT',test=true},
 {ref='assault',name='ASSAULT',test=true},
 {ref='rescue',name='PRISONER RESCUE',test=true},
 {ref='zrounds',name='ZOMBIE ROUNDS',base='war'}   -- [zrounds] round-based zombies on MP maps, wzmZombies.lua (base mode TDM; bots only on the other team)
})

-- Extend the original Select Mode button with local BR and Multiplayer choices.
local lab=ProjectWZMLocalCustomization
if not lab or not lab.autoReady then return 'waiting-local-lobby' end
local function api(t,h)for k,v in pairs(t)do if tostring(k):find(h,1,true)then return v end end error(h)end
local flow=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
local top=LUI.FlowManager.GetStackTop(flow)
if not top or top.name~='MainMenuMobile' or not top.menu then return 'waiting-main-menu' end
if top.opening or not top.onTop or not DataSources.frontEnd.frontend3D.isSceneRenderable:GetValue(0)then return 'waiting-settled-lobby' end
local menu=top.menu
local function find(e,id)
 if e.id==id then return e end
 local c=e:getFirstChild();while c do local r=find(c,id);if r then return r end;c=c:getNextSibling()end
end
local trigger=find(menu,'MobileGameModeSelected')
if not trigger then return 'waiting-map-button' end
if lab.mapChoiceButton==trigger then return 'map-choice-ready:'..tostring(lab.selectedMap)end
lab.mapChoiceButton=trigger
-- Offline port: default to Multiplayer MEAT / Team Deathmatch. The frontend preloads the selected map's zones,
-- and the Battle Royale preload (ingame_br + mp_mgl_escape4) left too little script-string memory for an MP match.
lab.selectedMap=lab.selectedMap or 'mp_mgl_slaughterhouse'
lab.mpMode=lab.mpMode or 'war'
lab.botDifficulty=lab.botDifficulty or 0
if lab.squadSize~=1 and lab.squadSize~=2 and lab.squadSize~=3 and lab.squadSize~=4 then lab.squadSize=2 end
local squadNames={[1]='SOLOS',[2]='DUOS',[3]='TRIOS',[4]='QUADS'}   -- SOLOS (2026-12-07): every player is a squad of one
local brMaps={{ref='mp_mgl_escape4',name='REBIRTH ISLAND'},{ref='mp_mgl_verdansk',name='VERDANSK'}}
-- largest BR lobby per map (players, host included)
-- Offline port: most BOTS per map (2026-12-06: Rebirth 64; [br150] 2026-12-17: Verdansk 149 = a 150-player lobby, since
-- the code patches that double the GSC script pools (DEV ERROR 5225 / 5224) and the 4 MB snapshot buffer); the lobby =
-- bots + host, rounded up to whole squads. Verdansk holds 50 squads at most: bots <= 50 x squad size - 1
-- (ProjectWZMBRSquadCap). ProjectWZMBRLobby = the largest lobby that gives (players, host included).
rawset(_G,'ProjectWZMBRBots',{mp_mgl_verdansk=149,mp_mgl_escape4=64})
rawset(_G,'ProjectWZMBRLobby',{mp_mgl_verdansk=150,mp_mgl_escape4=68})
rawset(_G,'ProjectWZMBRSquadCap',{mp_mgl_verdansk=50})
-- the phone has none of the PC's code patches for the bigger pools: 31 bots there, as before
 if (type(rawget(_G,'WZM_CFG'))=='table' and WZM_CFG.platform=='android') or (type(rawget(_G,'ProjectWZMGfx'))=='table' and ProjectWZMGfx.android) then ProjectWZMBRBots.mp_mgl_verdansk=31 ProjectWZMBRLobby.mp_mgl_verdansk=32 end
-- Resurgence per map: the BR sub-mode value that switches the game's server scripts to Resurgence (nil = map without it)
-- [brpolish] classic Battle Royale (no Resurgence) on Verdansk: the game's own bot BR sub-mode "aladdin" (WZM's bot
-- lobbies): the original bot think (plane jumps, loadouts, loot, shop, killstreaks, circle) and UI bots (lab_offline.c br_polish.inc)
rawset(_G,'ProjectWZMBRClassic',{mp_mgl_verdansk='aladdin'})
-- [zxp][havoc] Zombie Royale and Havoc on Rebirth in the BR mode selector, beta and stable, on PC (Luka 2026-12-22
-- "Show them on PC", 2026-12-23 "Nuketown will be in stable havoc and zombies too") and on phones (2026-12-23 "Build zombies
-- royale and havoc on phones"; their parts there: wzm_android.js [zxp] [havoc]). No ProjectWZMGfx yet = not shown, the dev flags always.
-- ProjectWZMBeta: a build from the beta channel (net_channel, runtime/wzmnet.c wzm_channel()); only for the word BETA in the names.
rawset(_G,'ProjectWZMBeta',function()
 local G=rawget(_G,'ProjectWZMGfx') local c=type(G)=='table' and G.cfg or nil
 return type(c)=='table' and c.net_channel=='beta'
end)
rawset(_G,'ProjectWZMPCMode',function(flag)
 if rawget(_G,flag)==true then return true end
 return type(rawget(_G,'ProjectWZMGfx'))=='table'
end)
rawset(_G,'ProjectWZMBRResurgence',{mp_mgl_escape4='resurgence_mgl',mp_mgl_verdansk='resurgence_mgl'})
-- [moremodes] more Battle Royale modes that 3.10 still carries (2026-12-16), picked as lab.brResurgence = id (0..4 are
-- classic, Resurgence, Rumble, Zombie Royale, Havoc). sub = the BR sub-mode: br_gametype_<sub>.gsc starts itself when the
-- sub-mode dvar has its name; res = runs as Resurgence; sw = an add-on of the normal modes behind a script dvar of its own,
-- set by the runtime (main.c mode_switch); loot = its set in mp/loot/br. test = only with ProjectWZMMoreModes.
-- script = br_gametype_<script>.gsc for a mode that WZM's ingame_br does not list (it names 11 mode scripts, only those get
-- loaded, the others ran as plain Battle Royale): the runtime loads it in place of the unused br_gametype_aladdin (rt.c 0x2599d14).
rawset(_G,'ProjectWZMBRModes',{
 {id=5,name='HIGH VOLTAGE',res=true,sw='shock',kiosk='shock_mgl',test=true,desc='Lightning strikes the players and gives them random boosts'},
 {id=6,name='ARCADE ROYALE',sw='arcade',kiosk='arcade_royale',loot='arcade_mgl',test=true,desc='Arcade loadouts, power-ups and respawns'},
 {id=7,name='ARMS RACE',sw='armsrace',kiosk='mgl_arms_race1',test=true,desc='The buy stations change their weapons all the time'},
 {id=8,name='JUGGERNAUT DROPS',sw='juggdrops',test=true,desc='Juggernaut suits drop in on the map'},
 {id=9,name='MINI ROYALE',sub='mini_mgl',loot='mini_mgl',test=true,desc='A smaller circle and a faster match'},
 {id=10,name='PLUNDER',sub='plunder',kiosk='plunder_mgl',loot='plunder_mgl',time=1800,goal=1000000,test=true,desc='Collect cash and deposit it, with respawns'},
 {id=11,name='KILL COUNT',sub='killcount',sw='killcount',test=true,desc='Eliminations close the circle'},
 {id=12,name='CHAMPION',sub='champion',test=true,desc='Resurgence with its own rules'},
 {id=13,name='PLAYGROUND',sub='playground',kiosk='playground_mgl',loot='playground_mgl',test=true,desc='Free practice on the map'},
 {id=14,name='KINGSLAYER',sub='kingslayer',script='kingslayer',test=true,desc='Hunt the leader'},
 {id=15,name='TRUCK WAR',sub='truckwar',script='truckwar',kiosk='truckWar',test=true,desc='Every squad has an armored truck'},
 {id=16,name='PROP HUNT',sub='prop',script='prop',test=true,desc='Hide as an object or hunt'},
 {id=17,name='JUGGERNAUT ROYALE',sub='jugg',script='juggernaut',test=true,desc='Fight for the juggernaut suits'},
 {id=18,name='EVAC',sub='evac',script='evac',test=true,desc='Reach the helicopter'},
 {id=19,name='EXTRACTION',sub='extract',script='extraction',test=true,desc='Collect cash and fly out with it'},
 {id=20,name='BLOOD MONEY',sub='risk',script='risk',kiosk='risk',time=1800,goal=1000000,test=true,desc='Plunder with higher stakes'},
 {id=21,name='DMZ',sub='dmz',kiosk='dmz',time=1500,desc='Loot and extract'},   -- its own choice on the start screen (Luka 2026-12-17)
 {id=22,name='SANDBOX',sub='sandbox',script='sandbox',kiosk='sandbox',test=true,desc='Developer mode'},
 {id=23,name='ZOMBIE ROUNDS',res=true,map='mp_mgl_escape4',solo=true,desc='Round-based zombies: the bots come at you in rounds and only punch; where you land is your arena'},   -- [zrounds] wzmZombies.lua
})
-- the entry for a BR mode id, nil when it is none of these or not offered
rawset(_G,'ProjectWZMBRMode',function(id)
 for _,m in ipairs(ProjectWZMBRModes or {}) do if m.id==tonumber(id) then
  if m.test and rawget(_G,'ProjectWZMMoreModes')~=true then return nil end
  if m.dev and rawget(_G,m.dev)~=true then return nil end   -- [zrounds] dev flag of its own
  if m.map and rawget(_G,'ProjectWZMLocalCustomization') and ProjectWZMLocalCustomization.selectedMap~=m.map then return nil end   -- [zrounds] one map only
  return m
 end end
end)
local function isMP()for _,m in ipairs(ProjectWZMMPMaps)do if m.ref==lab.selectedMap then return true end end return false end
-- Offline port: number of bots. MP: 1..11 in a 12-player lobby, split over both teams (default 11).
-- BR: lobby up to 100 players on Verdansk and 48 on Rebirth, in whole squads; bots = lobby - 1 at most, default 31
-- (the old 32-player lobby; a full Verdansk costs a lot of CPU). Kept per map in lab.botsMP / botsVerdansk /
-- botsRebirth; wzmGraphics.lua saves them in wzm_settings.ini [game] bots_mp / bots_verdansk / bots_rebirth.
local function botKey()if isMP()then return 'botsMP' end return lab.selectedMap=='mp_mgl_verdansk' and 'botsVerdansk' or 'botsRebirth' end
local function botMax()
 if isMP()then return 11 end
 local m=ProjectWZMBRBots[lab.selectedMap] or 31
 local cap=ProjectWZMBRSquadCap[lab.selectedMap]   -- [br150] at most 50 squads
 if cap and lab.brResurgence~=2 then m=math.min(m,cap*(lab.squadSize or 1)-1) end
 return m
end
local function botCount()
 local v=lab[botKey()];local m=botMax()
 if type(v)~='number' then v=isMP()and 11 or 31 end
 if v<1 then v=1 elseif v>m then v=m end
 return v
end
local function setBots(v)
 local m=botMax();if v<1 then v=1 elseif v>m then v=m end
 lab[botKey()]=v
end
local function refresh()
 do local H=rawget(_G,'ProjectWZMGfx') if type(H)=='table' and H.mapOk then lab.selectedMap=H.mapOk(lab.selectedMap) end end   -- [bo6vd] this picker is the one of MAIN MENU STYLE = MOBILE
 local name=lab.selectedMap
 for _,list in ipairs({brMaps,ProjectWZMMPMaps})do for _,m in ipairs(list)do if m.ref==lab.selectedMap then name=m.name end end end
 local mode=squadNames[lab.squadSize]
 if isMP()then for _,m in ipairs(ProjectWZMMPModes)do if m.ref==lab.mpMode then mode=m.name end end end
 local n=botCount()
 local title=find(trigger,'Title');if title then title:setText(name)end
 local subtitle=find(trigger,'Subtitle');if subtitle then subtitle:setText(mode..' | '..n..(n==1 and ' BOT' or ' BOTS'))end
 local H=rawget(_G,'ProjectWZMGfx')   -- [guestmap] not over the host's map
 if type(H)=='table' and H.mapPut then H.mapPut((ProjectWZMRealMap(lab.selectedMap))) else api(Dvar,'e3cb005036e0c0f')('#x3ef237da69bb64ef6',(ProjectWZMRealMap(lab.selectedMap))) end
end
local open
open=function(tab)
 if lab.mapOverlay then return true end
 local mp=tab=='mp' or (tab~='br' and isMP())
 local overlay=LUI.UIButton.new();overlay.id='LocalMapChoice';overlay:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
 local bg=LUI.UIImage.new();bg:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);bg:SetRGBFromInt(0);bg:SetAlpha(0.94);overlay:addElement(bg)
 local function close()lab.mapOverlay=nil;overlay:RemoveFromParent()end
 local function text(parent,value,x,y,w,h,size)
  local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:SetFont(FONTS.GetFont(FONTS.PrimaryBold.File));e:SetFontSize(size*_1080p);e:SetAlignment(LUI.Alignment.Center);e:setText(value);parent:addElement(e)
 end
 local function button(id,value,x,y,w,h,selected,action,size)
  local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  local fill=LUI.UIImage.new();fill:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);fill:SetRGBFromInt(selected and 5599060 or 2631720);e:addElement(fill)
  text(e,value,-w/2,-20,w,40,size or 27)
  e:registerEventHandler('button_action',function()action();return true end);overlay:addElement(e)
 end
 text(overlay,'SELECT MODE',-500,-460,1000,55,38)
 button('LocalBR','BATTLE ROYALE',-620,-375,400,75,not mp,function()close();open('br')end)
 button('LocalMP','MULTIPLAYER',-200,-375,400,75,mp,function()close();open('mp')end)
 -- Offline port: LAN PLAY (host or join a match with other PCs on the home network) is the third mode here; its page
 -- is in wzmGraphics.lua (ProjectWZMGfx.lanOpen) and starts with this menu's multiplayer map and mode.
 button('LocalLAN','LAN PLAY',220,-375,400,75,false,function()
  local G=rawget(_G,'ProjectWZMGfx')
  if G and G.lanOpen then close();G.lanFrom(lab,ProjectWZMMPMaps,ProjectWZMMPModes);G.lanOpen(menu) end
 end)
 -- [ftue] TRAINING: the game's own first-boot orientation match (mp_mgl_ftue_downtown; beta, 2026-12-16)
 button('LocalTraining','TRAINING',640,-462,300,60,false,function()
  local st=rawget(_G,'ProjectWZMMatchStart')
  if st and st.startTraining and st.phase=='idle' then close();st.startTraining(menu) end
 end,24)
 local maps=mp and ProjectWZMMPMaps or brMaps
 for i,m in ipairs(maps)do
  local entry=m;local x=-620+((i-1)%2)*640;local y=-270+math.floor((i-1)/2)*95
  local H=rawget(_G,'ProjectWZMGfx') local no=type(H)=='table' and H.noVd and H.noVd(entry.ref)   -- [bo6vd] shown, not chosen
  button('LocalMap_'..entry.ref,no and entry.name..' (BO6 GUNS OFF ONLY)' or entry.name,x,y,600,75,lab.selectedMap==entry.ref,function()if no then return end lab.selectedMap=entry.ref;refresh();close();open(mp and 'mp' or 'br')end)
 end
 if mp then
  local shown={} for _,m in ipairs(ProjectWZMMPModes)do if ProjectWZMModeOK(lab.selectedMap,m.ref) then shown[#shown+1]=m end end   -- [nktown]
  for i,m in ipairs(shown)do local mode=m
   button('LocalMode_'..mode.ref,mode.name,-930+((i-1)%3)*620,-55+math.floor((i-1)/3)*85,600,70,lab.mpMode==mode.ref,function()lab.mpMode=mode.ref;refresh();close();open('mp')end,25)
  end
 else
  text(overlay,'SQUAD SIZE',-500,-65,1000,40,25)
  for size=1,4 do local value=size
   button('LocalSquad_'..value,squadNames[value],-930+(value-1)*470,0,450,80,lab.squadSize==value,function()lab.squadSize=value;refresh();close();open('br')end)
  end
 end
 text(overlay,'BOT DIFFICULTY',-500,135,1000,40,25)
 for i,name in ipairs({'RECRUIT','REGULAR','HARDENED','VETERAN'})do local value=i-1
  button('LocalDifficulty_'..value,name,-620+value*315,190,295,75,lab.botDifficulty==value,function()lab.botDifficulty=value;close();open(mp and 'mp' or 'br')end,24)
 end
 text(overlay,mp and 'BOTS (SPLIT OVER BOTH TEAMS, UP TO 11)' or ('BOTS (UP TO '..botMax()..' ON THIS MAP)'),-500,285,1000,40,25)
 for i,step in ipairs(mp and {-5,-1,1,5} or {-10,-1,1,10})do local d=step;local x=({-620,-425,245,440})[i]
  button('LocalBots_'..i,(d>0 and '+' or '')..d,x,340,180,75,false,function()setBots(botCount()+d);refresh();close();open(mp and 'mp' or 'br')end,27)
 end
 do local n=botCount();text(overlay,n..(n==1 and ' BOT' or ' BOTS'),-230,357,460,45,34)end
 button('LocalModeDone','DONE',-300,440,600,80,false,function()refresh();close()end,30)
 overlay:registerEventHandler('button_secondary',function()close();return true end)
 lab.mapOverlay=overlay;menu:addElement(overlay);return true
end
lab.openModeMenu=open   -- LAN PLAY's BACK returns here
trigger:registerEventHandler('button_action',function()return open()end)
trigger:registerEventHandler('button_action_disable',function()return open()end)
trigger:SetButtonDisabled(false);refresh()
return 'map-choice-ready:'..lab.selectedMap

end)() end
if lab and lab.mapChoiceButton and lab.selectedMap=="mp_mgl_verdansk" and not lab.verdanskDownloadChecked then
 local packs=native(CDNI,"54a1c71f3a918166")()
 for _,pack in ipairs(packs) do
  if pack.type==4 and tostring(pack.map):find("43f09a1075a2731e",1,true) then
   if pack.status==0 or pack.status==3 then native(CDNI,"d405c27a630cef14")(pack.index,0) end
   lab.verdanskDownloadChecked=true
   break
  end
 end
end
do local unused=(function()
local lab=ProjectWZMLocalCustomization
if not lab or not lab.mapChoiceButton then return "waiting-map-picker" end
if lab.matchInstalled then return "match-handler-ready" end
local state={phase="idle",gen=0}
local selectionBots={}
rawset(_G,"ProjectWZMMatchStart",state)
-- Offline port (2026-12-05): the PC main menu's START MATCH shows this state (wzmGraphics.lua G.scTick) and its CANCEL
-- calls state.cancel(): possible until MP_COMMON.StartPrivateMatch has been called (state.started). A cancel makes the
-- pending Wait callbacks of this start do nothing (state.gen) and returns to idle, like "ready-again" after a match.
state.cancel=function()
 if state.phase=="idle" or state.started then return false end
 state.gen=(state.gen or 0)+1;state.phase="idle";state.sawGame=false;state.error=nil
 return true
end
local function n(t,h)
 for k,v in pairs(t) do if tostring(k):find(h,1,true) then return v end end
 error("Missing match binding "..h)
end
-- [zxp] The BR sub-mode dvar. Written only once while the start runs, the first match of a session came up with it empty
-- (plain BR instead of the chosen mode, 2026-12-15 test); with an earlier write it kept its value. So it is written when
-- the start begins, with the loot dvars and once more right before StartPrivateMatch; the value read back is logged.
local function brSubMode(where)
 local v=""
 if state.mode=="br" and state.training then v="ftue_orientation"   -- [ftue] sub-mode mgl_subgametype_ftue
 elseif state.mode=="br" and state.brMode and state.brMode.sub then v=state.brMode.sub   -- [moremodes]
 elseif state.mode=="br" then v=state.brResurgence==3 and "zxp" or state.brResurgence==2 and "rumble_mgl" or state.brResurgence==1 and (ProjectWZMBRResurgence or {})[state.map] or (ProjectWZMBRClassic or {})[state.map] or "" end   -- [brpolish] classic Verdansk = "aladdin"
 pcall(function() n(Dvar,"e3cb005036e0c0f")("#x37611a2790a0bf7fe",v) end)
 do local H=rawget(_G,"ProjectWZMGfx") if type(H)=="table" and type(H.pending)=="table" then H.pending[#H.pending+1]="zr:zxp="..(v=="zxp" and 1 or 0) H.pending[#H.pending+1]="zr:variant="..((state.mode=="br" and state.brMode and state.brMode.id==23) and 1 or 0) end end   -- [zrounds] Android: zombie players for Zombie Royale (PC: main.c script_dvar_zombies)
 local now="?" pcall(function() now=tostring(n(Dvar,"254084d7ca2317b")("#x37611a2790a0bf7fe")) end)
 -- [havoc] the runtime switches the game's br_havoc.gsc on or off for this match (main.c script_dvar_havoc)
 do local H=rawget(_G,"ProjectWZMGfx") if type(H)=="table" and type(H.pending)=="table" then H.pending[#H.pending+1]="havoc:"..((state.mode=="br" and state.havoc) and 1 or 0)
  local bm=state.mode=="br" and state.brMode or {} H.pending[#H.pending+1]="modesw:"..(bm.sw or "none")..","..(bm.kiosk or "")..","..(bm.script or "")
  H.pending[#H.pending+1]="bots:dmz="..(v=="dmz" and 1 or 0) end end   -- [moremodes] (main.c mode_switch)
 local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and type(G.log)=="table" then G.log[#G.log+1]="log:BR sub-mode ("..where.."): set '"..v.."', reads '"..now.."'" end
end
-- the other switches of a match: the tutorial's UI, Bit Party, armor plates
local function startSwitches()
 pcall(n(Dvar,"e3cb005036e0c0f"),"#x31ce1e9907350b93a",state.training and "ftue_orientation" or "")   -- [ftue] UI: CONDITIONS.IsFTUEOrientationMatch
 -- [bitparty] the runtime switches the game's Bit Party scripts on or off for this match (main.c script_dvar_bitparty)
 do local H=rawget(_G,"ProjectWZMGfx") if type(H)=="table" and type(H.pending)=="table" then H.pending[#H.pending+1]="bitparty:"..(state.mode=="bitparty" and 1 or 0) H.pending[#H.pending+1]="zr:mparmor="..((state.mode=="br" or state.mode=="zrounds") and 1 or 0) end end   -- [zrounds] plates on MP maps only in Zombie Rounds (Android)
end
-- [modeleft] (2026-12-23, online round) a hosted lobby's first multiplayer start (wzmGraphics.lua G.lanStart) doesn't run the start
-- below, so every switch kept the value of the match before: Hardhat TDM ran with DMZ's scripts. It calls this for its mode.
state.lanSwitches=function(mode)
 local m,t=state.mode,state.training
 state.mode=mode;state.training=nil
 local ok,err=pcall(function() startSwitches() brSubMode("lan start") end)
 state.mode=m;state.training=t
 return ok,err
end
-- the name a map is started under on a base / high device tier (PC; no tier in G.cfg on Android): also for G.lanStart
state.tierMap=function(map)
   local G=rawget(_G,"ProjectWZMGfx") local t=type(G)=="table" and type(G.cfg)=="table" and tonumber(G.cfg.tier) or -1
   if map=="mp_mgl_verdansk" and t>=1 then return map..(t==2 and "_high" or "_base") end
   return map
end
-- a multiplayer mode's rules after its defaults are loaded: also for a hosted lobby's first start (state.lanSwitches, G.lanStart)
state.modeRules=function(mode)
   local set,get=n(MatchRules,"9550565068844cb"),n(MatchRules,"3a9f1f51625857f")
   -- [gunfight] the game's ready-made Gunfight weapon lists (arenaLoadouts 2..6, default 2) are empty in 3.10: fists only.
   -- 1 = everyone brings the loadout they picked (2026-12-22)
   if mode=="arena" then pcall(set,"arenaData","arenaLoadouts",1) end
   -- match rules from the PC main menu (RULES page, wzmGraphics.lua): written after the mode loaded its defaults above
   if mode~="br" then
    local custom=rawget(_G,"ProjectWZMLocalCustomization")
    if type(custom)=="table" and type(custom.rules)=="table" then
     for field,value in pairs(custom.rules) do pcall(set,"commonOption",field,value) end
    end
   end
   -- [survival] no time / score limit, unlimited respawns (wzmSurvival.lua counts the team's lives and ends the run)
   if mode=="survival" then
    for _,pair in ipairs({{"timeLimit",0},{"scoreLimit",0},{"numLives",0},{"winLimit",1}}) do pcall(set,"commonOption",pair[1],pair[2]) end
   end
   -- [zrounds] no time / score limit, unlimited respawns, armor plates (wzmZombies.lua counts the lives and ends the run)
   if mode=="zrounds" then
    for _,pair in ipairs({{"timeLimit",0},{"scoreLimit",0},{"numLives",0},{"winLimit",1},{"allowArmor",true}}) do local ok=pcall(set,"commonOption",pair[1],pair[2]) local rd,v=pcall(get,"commonOption",pair[1]) local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and type(G.log)=="table" then G.log[#G.log+1]="log:zombies: rule "..pair[1].." set "..tostring(ok).." reads "..tostring(rd and v) end end
   end
end
local function start(menu)
 if state.phase~="idle" then return true end
 local selection=ProjectWZMLocalCustomization
 if selection.squadSize~=1 and selection.squadSize~=2 and selection.squadSize~=3 and selection.squadSize~=4 then return false end
 state.training=nil   -- [ftue]
 state.map=selection.selectedMap
 state.squadSize=tonumber(selection.brResurgence)==21 and (selection.selectedMap=="mp_mgl_escape4" or selection.selectedMap=="mp_mgl_verdansk") and 3 or selection.squadSize   -- [moremodes] DMZ: always trios
 state.mode="br"
 for _,m in ipairs(ProjectWZMMPMaps or {})do if m.ref==state.map then state.mode=selection.mpMode or "war" end end
 if state.mode~="br" and not ProjectWZMModeOK(state.map,state.mode) then state.mode="war" end   -- [nktown] a mode this map does not offer
 -- [poi] a POI map entry: the real map + its locale
 state.locale=nil
 do local real,loc=ProjectWZMRealMap(state.map) if loc then state.map=real;state.locale=loc end end
 local valid=state.mode=="br" and (state.map=="mp_mgl_escape4" or state.map=="mp_mgl_verdansk")
 for _,m in ipairs(ProjectWZMMPModes or {})do if m.ref==state.mode then valid=true end end
 if not valid then return false end
 state.difficulty=selection.botDifficulty or 0
 -- Battle Royale: its own difficulty (BOTS page), 0..4; 4 = ELITE: the game gets VETERAN, the runtime sharpens the bots
 state.brDifficulty=tonumber(selection.brDifficulty) or 4
 -- Battle Royale mode (BR page): 1 = Resurgence (the game's own: respawn timer while a squad mate lives, redeploy by
 -- skydive, no gulag), 0 = classic (gulag), 2 = Rumble (Verdansk only: br_gametype_rumble_mgl, two teams in one area of
 -- the map, respawns; [rumble] 2026-12-10)
 state.brResurgence=tonumber(selection.brResurgence) or 1
 if state.brResurgence==2 and (state.map~='mp_mgl_verdansk' or rawget(_G,'ProjectWZMRumbleTest')~=true) then state.brResurgence=1 end   -- [rumble] dev only for now
 if state.brResurgence==3 and (state.map~='mp_mgl_escape4' or not ProjectWZMPCMode('ProjectWZMZombieTest')) then state.brResurgence=1 end   -- [zxp]
 -- [havoc] 4 = Havoc: Resurgence on Rebirth plus the game's own modifiers
 state.havoc=state.brResurgence==4 and state.map=='mp_mgl_escape4' and ProjectWZMPCMode('ProjectWZMHavocTest')
 state.brMode=state.mode=='br' and ProjectWZMBRMode(state.brResurgence) or nil   -- [moremodes]
 if state.brMode and state.brMode.solo then state.squadSize=1 end   -- [zrounds] ZOMBIE ROUNDS: the player alone (the bots are the zombies)
 if state.brResurgence>4 then state.brResurgence=(state.brMode==nil or state.brMode.res) and 1 or 0 end
 if state.brResurgence~=2 and state.brResurgence~=3 then state.brResurgence=state.brResurgence~=0 and 1 or 0 end
 state.rumbleArea=tostring(selection.rumbleArea or 'random'):gsub('[^%w_]','')   -- [rumble] area name or random (runtime rt_rumble_set)
 selectionBots={mp=selection.botsMP,verdansk=selection.botsVerdansk,rebirth=selection.botsRebirth,survival=selection.botsSurvival}
 -- Offline port: the BOTS page (wzmGraphics.lua) sets bots and difficulty per team for Multiplayer
 state.allies=tonumber(selection.botsAllies);state.opponents=tonumber(selection.botsOpponents)
 state.diffAllies=tonumber(selection.botDifficultyAllies);state.diffOpponents=tonumber(selection.botDifficultyOpponents)
 -- [side] SpecGru (0) plays on team 2 (allies), KorTac (1) on team 1 (axis)
 do local G=rawget(_G,"ProjectWZMGfx") local sd=type(G)=="table" and type(G.cfg)=="table" and tonumber(G.cfg.team_side) or 0
    state.side=(sd==1) and 1 or 0;state.hostTeam=(sd==1) and 1 or 2 end
 -- Offline port: a run with the base (full detail) content cannot load Verdansk; the main menu asks for a restart
 if state.map=="mp_mgl_verdansk" then local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and type(G.cfg)=="table" and tonumber(G.cfg.tier_base)==1 then return false end end
 do local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and G.noVd and G.noVd(state.map) then return false end end   -- [bo6vd] never with the BO6 guns loaded
 if state.map=="mp_mgl_verdansk" then
  local installed=false
  for _,pack in ipairs(n(CDNI,"54a1c71f3a918166")()) do if pack.type==4 and tostring(pack.map):find("43f09a1075a2731e",1,true)then installed=pack.status==5 end end
  if not installed then return false end
 end
 state.phase="hosting";state.started=nil;state.gen=(state.gen or 0)+1
 local gen=state.gen
 ProjectWZMSetLocalMode()
 Lobby.SetupSystemLinkDvars()
 brSubMode("start")
 n(Engine,"b81a5136c5503e4")(CoD.GetMPSystemLinkCfg(),0)
 n(Social,"4cffbe37f5e69bb")(0,"SystemLinkMenu PostLoadFunc")
 menu:Wait(1200).onComplete=function() if state.gen==gen and state.phase=="hosting" then state.phase="create" end end
 return true
end
-- [ftue] The original orientation match ("training", first boot of the real game; beta, 2026-12-16): Battle Royale on
-- mp_mgl_ftue_downtown with BR sub-mode "ftue_orientation"; the runtime (lab_offline.c ftue_map) turns the scripted
-- tutorial on for this map. Solo, no lobby bots: the tutorial adds its own bots (addbot) for each step.
state.startTraining=function(menu)
 if state.phase~="idle" then return false end
 state.training=true;state.brMode=nil;state.havoc=nil
 state.map="mp_mgl_ftue_downtown";state.squadSize=1;state.mode="br";state.locale=nil
 state.difficulty=0;state.brDifficulty=1;state.brResurgence=1;state.rumbleArea=""
 state.allies=nil;state.opponents=nil;state.side=0;state.hostTeam=2
 state.phase="hosting";state.started=nil;state.gen=(state.gen or 0)+1
 local gen=state.gen
 ProjectWZMSetLocalMode()
 Lobby.SetupSystemLinkDvars()
 n(Engine,"b81a5136c5503e4")(CoD.GetMPSystemLinkCfg(),0)
 n(Social,"4cffbe37f5e69bb")(0,"SystemLinkMenu PostLoadFunc")
 menu:Wait(1200).onComplete=function() if state.gen==gen and state.phase=="hosting" then state.phase="create" end end
 return true
end
rawset(_G,"ProjectWZMMatchTick",function()
 -- Offline port: after a match (left or finished) the start state stayed at "loading", so Play did nothing and the
 -- lobby kept reporting "local-play:phase=loading". Back in the front end once the match was seen: ready again.
 local inGame=false
 pcall(function() inGame=CONDITIONS.InGame() and true or false end)
 if inGame and state.phase~="idle" then state.sawGame=true end
 if state.sawGame and not inGame and (state.phase=="loading" or state.phase=="error") then
  state.phase="idle";state.sawGame=false;state.button=nil;state.error=nil;state.started=nil
  return "local-play:ready-again"
 end
 local flow=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
 local top=LUI.FlowManager.GetStackTop(flow)
 if not top or not top.menu or top.name~="MainMenuMobile" then return end
 local menu=top.menu
 local layout=menu.MobileMainHubLayout
 local panel=layout and layout.MobilePlayPanel
 local button=panel and panel.MobilePlayButton
 if not button then return "local-play:waiting-button" end
 if state.button~=button then
  button:registerEventHandler("button_action",function() return start(menu) end)
  button:registerEventHandler("button_action_disable",function() return start(menu) end)
  button:SetButtonDisabled(false)
  state.button=button
  return "local-play:bound"
 end
 -- [ftue] first boot of a fresh install ([game] ftue_done = 0): the training starts once by itself, like the real game's
 -- first boot. The flag is saved at the start, so a later boot never forces it again (TRAINING on SELECT MODE replays it).
 -- Only on a fresh profile ([stats] matches = 0): someone who has played before is not forced into it (ftue_done is
 -- just set). The fall through the map is fixed in lab_offline.c ([ftue] heli exit), played to VICTORY 2026-12-16.
 -- Not on Android: the runtime part (ftue_map script dvars, heli exit) is PC only, the player would fall through the map there.
 if state.phase=="idle" and not state.ftueChecked and not (type(rawget(_G,"ProjectWZMGfx"))=="table" and rawget(_G,"ProjectWZMGfx").android) then
  local G=rawget(_G,"ProjectWZMGfx")
  local cfg=type(G)=="table" and type(G.pending)=="table" and type(G.cfg)=="table" and G.cfg or nil
  if cfg and cfg.team_side~=nil then
   state.ftueChecked=true
   if tonumber(cfg.ftue_done)==0 then
    cfg.ftue_done=1;G.pending[#G.pending+1]="set:ftue_done=1"
    if (tonumber(cfg.stat_matches) or 0)>0 then return "local-play:ftue-skipped (played before)" end
    local gen=state.gen
    menu:Wait(2500).onComplete=function() if state.gen==gen and state.phase=="idle" then state.startTraining(menu) end end
    return "local-play:ftue-first-boot"
   end
  end
 end
 if state.phase=="create" then
  -- bots picked on the mode card. MP: 12-player lobby, 1..11 bots (default 11). BR: the lobby holds the bots + host
  -- in whole squads; up to 31 bots on Verdansk, 64 on Rebirth (ProjectWZMBRBots); default 31 bots.
  if state.mode=="br" then
   local maxBots=(rawget(_G,"ProjectWZMBRBots") or {})[state.map] or 31
   local v=state.map=="mp_mgl_verdansk" and selectionBots.verdansk or selectionBots.rebirth
   if type(v)~="number" then v=31 end
   local testBots=rawget(_G,"ProjectWZMBRBotsTest")   -- [br150] test hook: more real bots than the menu allows
   local cap=(rawget(_G,"ProjectWZMBRSquadCap") or {})[state.map]   -- [br150] at most 50 squads
   if cap and state.brResurgence~=2 then maxBots=math.min(maxBots,cap*(state.squadSize or 1)-1) end
   if type(testBots)=="number" then v=testBots maxBots=testBots end
   if state.brMode and state.brMode.id==21 then v=tonumber(rawget(_G,"ProjectWZMDmzBots")) or (state.map=="mp_mgl_verdansk" and math.min(maxBots,99) or maxBots) end   -- [moremodes] DMZ: always full (Luka 2026-12-18), Verdansk 33 grunt trios (G.dmzBots); the global is for tests
   if v<1 then v=1 elseif v>maxBots then v=maxBots end
   state.bots=v
   if state.brResurgence==2 then state.squadSize=math.max(2,math.ceil((v+1)/2)) end   -- [rumble] two teams = two squads
   state.playerCount=math.ceil((v+1)/state.squadSize)*state.squadSize
   -- [br150] test hook: a bigger lobby (team slots, survival curve) than the bots that connect
   local uiTotal=rawget(_G,"ProjectWZMBRUiTotal")
   if type(uiTotal)=="number" and uiTotal>state.playerCount then state.playerCount=math.ceil(uiTotal/state.squadSize)*state.squadSize end
   if state.training then state.bots=0;state.playerCount=24 end   -- [ftue] the tutorial adds its own bots
  else
   local v=selectionBots.mp
   if type(v)~="number" then v=11 end
   if v<1 then v=1 elseif v>11 then v=11 end
   if state.allies and state.opponents then   -- per-team bots (BOTS page): host's team 0..5, enemy team 0..6
    state.allies=math.max(0,math.min(5,state.allies));state.opponents=math.max(0,math.min(6,state.opponents))
    v=state.allies+state.opponents
   end
   state.bots=v;state.playerCount=12
  end
  -- This dvar supplies the host's actual player limit (default 16).
  n(Dvar,"2414681ecab880f")("#x3818c699a5caaee4f",state.playerCount)
  state.phase="start"
  -- LAN PLAY: other players are in our lobby. Creating the local match lobby (native, lab_offline.c) re-creates the
  -- party and drops them, so the host played alone; start the match on the lobby we already have instead.
  -- (the lobby member list also holds the bots of the last match: count players only, bots have 32-bit ids)
  local members=0
  pcall(function()
   local n=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 0
   for i=0,math.min(n,18)-1 do
    local x=tonumber(LUI.DataSourceInGlobalModel.new("alwaysLoaded.activeParty.members."..i..".xuid"):GetValue(0)) or 0
    if x>4294967296 then members=members+1 end
   end
  end)
  -- BR: map, squad size and bot difficulty go with it, so the native side sets up the BR bot director and squad
  -- placement for this match as it does for "local-create-match-lobby" (2026-12-07: online starts had no BR bot setup)
  -- [realistic] Multiplayer: difficulty 5 = REALISTIC (BOTS page) is VETERAN for the game plus the human-like layer on
  -- the native side (hb_* in lab_offline.c / br_director.c), per team: ":<team 1 realistic>:<team 2 realistic>" goes with
  -- the start line (Enemy = team 1, Friendly = team 2, as set below; free-for-all: both from the opponents' difficulty)
  local rt=""
  if state.mode~="br" then
   local dA,dO=state.diffAllies or state.difficulty,state.diffOpponents or state.difficulty
   local ffa=false for _,m in ipairs(ProjectWZMMPModes or {}) do if m.ref==state.mode and m.ffa then ffa=true end end
   local r1,r2=dA==5,dO==5
   if ffa then r1,r2=dO==5,dO==5 elseif (state.hostTeam or 1)==2 then r1,r2=dO==5,dA==5 end
   rt=":"..(r1 and 1 or 0)..":"..(r2 and 1 or 0)
  end
  if members>1 then return "local-play:lan-lobby-start:"..members..(state.mode=="br" and (":"..state.map..":"..state.squadSize..":"..state.brDifficulty) or (":mp"..rt..":"..(state.locale or 0)..":"..state.map)) end   -- [modeleft] the map last
  return "local-create-match-lobby:"..state.map..":"..state.squadSize..":"..(state.mode=="br" and state.brDifficulty or 0)..rt..(state.mode~="br" and (":"..(state.locale or 0)) or "")
   ..((state.mode=="br" and state.brResurgence==2) and (":"..(state.rumbleArea~="" and state.rumbleArea or "random")) or "")   -- [rumble] BR line: map:squad:diff:area
 elseif state.phase=="start" then
  state.phase="loading"
  local gen=state.gen
  menu:Wait(250).onComplete=function()
   if state.gen~=gen then return end   -- cancelled (state.cancel)
   n(Dvar,"2414681ecab880f")("#x33c4bfc3d1fd6467f",-1)
   startSwitches()
   -- [survival] a mode with a base (SURVIVAL = TDM) loads the base mode's rules
   local rulesMode=state.mode
   for _,m in ipairs(ProjectWZMMPModes or {}) do if m.ref==state.mode and m.base then rulesMode=m.base end end
   n(MatchRules,"e859fda0484d3de")(rulesMode)
   -- Enable the original legacy rules buffer before editing it. Without
   -- this call GetData and SetData silently return no results.
   n(MatchRules,"4ab57db91146f919")(1)
   MLG.SetUsingMLGRules(false)
   local set=n(MatchRules,"9550565068844cb")
   local get=n(MatchRules,"3a9f1f51625857f")
   if state.mode=="br" then
   for _,pair in ipairs({{"teamSize",state.squadSize},{"squadSize",state.squadSize},{"lastStand",1},{"lastStandHealth",100},{"lastStandTimer",60},{"allowArmor",true}})do
    local ok,result=pcall(set,"commonOption",pair[1],pair[2])
    local readable,value=pcall(get,"commonOption",pair[1])
    if not ok or not readable or value~=pair[2] then
     state.phase="error";state.error="rules-not-applied:"..pair[1]..":"..tostring(result)..":"..tostring(value)
     return
    end
   end
   -- [pings] this rule is off in the recipes, and without it no player gets the ping system (scripts: level.usepingsystem):
   -- the ping button and the markers on the big map did nothing in Battle Royale and DMZ
   do local ok=pcall(set,"commonOption","allowCalloutMarkerPing",true) local _,v=pcall(get,"commonOption","allowCalloutMarkerPing")
    local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and type(G.log)=="table" then G.log[#G.log+1]="log:ping rule "..tostring(ok).." -> "..tostring(v) end end
   pcall(set,"commonOption","radarAlwaysOn",0)   -- no constant UAV: enemies show on the minimap only with a UAV, a shot or a ping (was 1)
   -- [moremodes] a mode with its own end (Plunder: cash goal and time). br.gsc takes both from these rules (reinitialize match
   -- rules, scr_br_timelimit / scr_br_scoreLimit); normal Battle Royale ends with the last squad and keeps the recipe's
   if state.brMode then
    for _,pair in ipairs({{"timeLimit",state.brMode.time},{"scoreLimit",state.brMode.goal}}) do if pair[2] then
     local ok,r=pcall(set,"commonOption",pair[1],pair[2]) local _,v=pcall(get,"commonOption",pair[1])
     local G=rawget(_G,"ProjectWZMGfx") if type(G)=="table" and type(G.log)=="table" then G.log[#G.log+1]="log:BR mode "..state.brMode.sub..": "..pair[1].." "..tostring(pair[2]).." -> "..tostring(v)..(ok and "" or " ("..tostring(r)..")") end
    end end
   end
   -- The native loot builder requires item definitions and a zone table.
   local setDvar=n(Dvar,"e3cb005036e0c0f")
   local lootMode=state.map=="mp_mgl_verdansk" and "horizontal" or "resurgence_mgl"
   if state.brResurgence==3 then lootMode="zxp_mgl" end   -- [zxp]
   if state.brMode and state.brMode.loot then lootMode=state.brMode.loot end   -- [moremodes]
   -- BR sub-mode (string dvar #x37611a2790a0bf7fe, read by the UI's CONDITIONS.IsResurgence / IsBRResurgenceMGL and by the
   -- server scripts: ui_br_resurgence_respawn_enabled = 1, the redeploy timer instead of the gulag; 2026-12-06)
   -- [zxp] Zombie Royale (2026-12-15, B-006): sub-mode "zxp" = br_gametype_zxp.gsc (still in 3.10's ingame_br), Rebirth only, its own
   -- loot set mp/loot/br/zxp_mgl/ (eliminated players come back as zombies)
   brSubMode("loot")
   setDvar("#x3e38e16d9fbf3fc43","mp/loot/br/horizontal/loot_item_defs.csv")
   setDvar("#x3add02e4fff48882f","mp/loot/br/"..lootMode.."/loot_table_zones.csv")
   -- BR retains its verified squad rules and placement.
   n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Friendly,0)
   n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Enemy,0)
   n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.FFA,state.bots)
   n(Lobby,"398f97ff7edb8b4")(Lobby.BotTeams.FFA,math.min(state.brDifficulty,3))
   else
    pcall(n(Dvar,"e3cb005036e0c0f"),"#x37611a2790a0bf7fe","")   -- no BR sub-mode (Resurgence) outside Battle Royale
    -- Native allocation: Friendly maps to team 2, Enemy to team 1.
    -- The local host spawns on team 1: five bots + host versus six bots.
    local ffa=false
    for _,m in ipairs(ProjectWZMMPModes or {}) do if m.ref==state.mode and m.ffa then ffa=true end end
    if ffa then   -- Free-for-All / Gun Game: every bot on its own
     n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Friendly,0)
     n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Enemy,0)
     n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.FFA,state.bots)
     n(Lobby,"398f97ff7edb8b4")(Lobby.BotTeams.FFA,math.min(state.diffOpponents or state.difficulty,3))   -- [realistic] 5 -> VETERAN
    else
    n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.FFA,0)
    -- bots picked on the mode card: the host's team gets the smaller half (11 = five + host versus six)
    local own=math.floor(state.bots/2)
    local opp=state.bots-own
    if state.allies and state.opponents then own=state.allies;opp=state.opponents end
    if state.mode=="arena" then own=math.min(own,1);opp=math.min(math.max(opp,1),2) end   -- Gunfight is 2 v 2
    if state.mode=="survival" then local nb=math.max(3,math.min(5,tonumber(selectionBots.survival) or 5)) own=nb;opp=nb end
    if state.mode=="zrounds" then own=0;opp=math.max(6,math.min(17,state.bots or 12)) end   -- [zrounds] every bot is a zombie (zrounds.c), the host plays alone   -- [survival] the host lands on team 1 or 2 at random: bots on both teams, those on the host's team are held parked (lab_offline.c), the others are the enemies
    -- [side] the side picked on the PC main menu ([game] team_side, wzmGraphics.lua): team 1 = axis = KorTac, team 2 =
    -- allies = SpecGru. The host asks the lobby party for that team (party_requestTeam, the game's own command; LAN guests
    -- ask for theirs from their own menu) and the host's bots ("Enemy" = team 1, "Friendly" = team 2) go to the same team.
    local hostTeam=state.hostTeam or 1
    local t1,t2,d1,d2=own,opp,state.diffAllies,state.diffOpponents
    if hostTeam==2 then t1,t2,d1,d2=opp,own,state.diffOpponents,state.diffAllies end
    n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Friendly,t2)
    n(Lobby,"e91bda4a0c29fab")(Lobby.BotTeams.Enemy,t1)
    n(Lobby,"398f97ff7edb8b4")(Lobby.BotTeams.Friendly,math.min(d2 or state.difficulty,3))   -- [realistic] 5 -> VETERAN
    n(Lobby,"398f97ff7edb8b4")(Lobby.BotTeams.Enemy,math.min(d1 or state.difficulty,3))
    pcall(n(Engine,"b81a5136c5503e4"),"party_requestTeam "..hostTeam,0)
    end
   end
   state.modeRules(state.mode)
   -- Offline port, base / high device tier: the map's zones are loaded under the tier's name (mp_mgl_verdansk_base);
   -- with the plain name the engine never found the map ready and the match stayed in loading.
   local mapName=state.tierMap(state.map)
   state.mapName=mapName
   n(Dvar,"e3cb005036e0c0f")("#x3ef237da69bb64ef6",mapName)
   n(Engine,"b81a5136c5503e4")("xupdatepartystate",0)
   n(Lobby,"5f9b0f2b5d6708c")(true)
   -- Let the host publish the newly enabled recipe before starting the map.
   -- [side] team modes: ask for the side's team once more right before the start; BR / free-for-all: no team asked
   do local teamMode=state.mode~="br" for _,m in ipairs(ProjectWZMMPModes or {}) do if m.ref==state.mode and m.ffa then teamMode=false end end
      state.teamMode=teamMode
      if not teamMode then pcall(n(Engine,"b81a5136c5503e4"),"party_requestTeam 0",0) end end
   menu:Wait(1500).onComplete=function()
    if state.gen~=gen then return end   -- cancelled (state.cancel)
    if state.teamMode then pcall(n(Engine,"b81a5136c5503e4"),"party_requestTeam "..tostring(state.hostTeam or 1),0) end
    brSubMode("match start")
    state.started=true   -- from here on the map loads: no cancel
    MP_COMMON.StartPrivateMatch(0)
   end
  end
  return "local-play:match-start-queued"
 elseif state.phase=="error" then
  return "local-play:"..tostring(state.error)
 end
end)
lab.matchInstalled=true
return "Local Play handler ready"

end)() end
if rawget(_G,"ProjectWZMMatchTick") then local result=ProjectWZMMatchTick();if result then return result end end
if lab and lab.persistence then local pending=lab.persistence.drain();if pending then return pending end end
-- Do not reload a front-end scene while the engine is preparing the map.
-- The main menu can remain visible during the private-match countdown.
local match=rawget(_G,"ProjectWZMMatchStart")
if match and match.phase~="idle" then return "local-play:phase="..tostring(match.phase) end
if lab and lab.persistenceProbe and not lab.persistenceReported then lab.persistenceReported=true;return "persistence-probe:"..lab.persistenceProbe end
if not lab then return "waiting-local-profile" end
local manager=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
local top=LUI.FlowManager.GetStackTop(manager)
local ready=DataSources.frontEnd.frontend3D.isSceneRenderable:GetValue(0)
if top and top.menu and top.onTop and not top.opening and ready and
 (top.name=="MainMenuMobile" or top.name=="MobileCustomizationHub") then
 if lab.lastVisibleMenu~=top.menu or lab.pendingPreviewRefresh then
  MainMenuMobileUtils.Set3DScene(top.menu,0)
  MainMenuMobileUtils.DisplayMainOperators(top.menu,0)
  lab.lastVisibleMenu=top.menu
  lab.pendingPreviewRefresh=false
 end
elseif top and top.menu then
 lab.lastVisibleMenu=nil
end
-- Cache the operator count; the list is static during local lobby use.
if not lab.operatorCount then lab.operatorCount=#OPERATOR.GetAllOperatorsDataTable(0) end
return "menu="..tostring(top and top.name)..";open="..tostring(top and top.menu~=nil)..";scene="..tostring(ready)..";operators="..tostring(lab.operatorCount)..";equipped="..tostring(OPERATOR.GetEquippedOperatorRef(0,OPERATOR.SuperFaction.WEST))
