Default.CallScript("dataAddOn\\scripts\\mapTools\\quests.lua")
local epStart, epLoad, epTick = onStarted, onLoaded, onLogicTick
function ep_t(en, pl) if ep_pl == true then return pl end return en end	-- the map keeps the language of the editor that saved it
function ep_gracz(p) if p == logic.pl_getUser() then return ep_czlowiek end return p end
function ep_swoj(p) if p == ep_czlowiek then return logic.pl_getUser() end return p end
function ep_wrogowie()
	local ja = logic.pl_getUser()
	for p = 0, 5 do
		if p ~= ja and ep_druzyny[p] ~= nil and ep_druzyny[p] ~= ep_druzyny[ja] and logic.pl_hasCastle(p) == true then return false end
	end
	return true
end
function ep_moje(x, y) return logic.map_getTerritoryPlayerId(x, y) == logic.pl_getUser() end
-- true when the building was there and is gone; a place where nothing ever stood does not count
function ep_zniknal(p, c)
	local n = "ep_byl"..c.x.."_"..c.y
	if logic.vi_isBuildingAtPosition(p, c.x, c.y, c.b) == true then
		if logic.sd_getValue(n) == nil then logic.sd_setValue(n, 1) end
		return false
	end
	return logic.sd_getValue(n) ~= nil
end
function ep_spelniony(quest, c)
	local ja, k = logic.pl_getUser(), c.k
	if k == 1 then return logic.pl_hasCastle(ep_gracz(c.g)) == false end
	if k == 2 then return logic.vi_allBuildingsDestroyed(ep_gracz(c.g)) == true end
	if k == 3 then return ep_wrogowie() end
	if k == 4 then return ep_moje(c.x, c.y) end
	if k == 5 then return ep_zniknal(ep_gracz(c.g), c) end
	if k == 6 then return logic.pl_getGoodAmount(ja, c.t) >= c.n end
	if k == 7 then return logic.pl_getMilitaryStrength(ja) >= c.n end
	if k == 8 then return logic.pl_getMilitaryStrength(ja) > logic.pl_getMilitaryStrength(ep_gracz(c.g)) end
	if k == 9 then return logic.getTick() >= c.n * 600 end
	if k == 10 then return logic.pl_hasReachedPlayer(ja, ep_gracz(c.g)) == true end
	if k == 11 then return logic.na_getShipCount(ja) >= c.n end
	return false
end
function ep_porazka(i, c)
	local k = c.k
	if k == 21 then return logic.getTick() >= c.n * 600 end
	if k == 22 then return ep_zniknal(ep_swoj(c.g), c) end
	if k == 23 then
		if ep_moje(c.x, c.y) then
			if logic.sd_getValue("ep_mialem"..i) == nil then logic.sd_setValue("ep_mialem"..i, 1) end
			return false
		end
		return logic.sd_getValue("ep_mialem"..i) ~= nil
	end
	if k == 24 then return logic.pl_hasCastle(ep_swoj(c.g)) == false end
	return false
end
function ep_nazwa(c)
	if c.nazwa ~= "" then return c.nazwa end
	local k = c.k
	local g = ""
	if c.g ~= nil then g = ep_t("player ", "gracza ")..(ep_gracz(c.g) + 1) end
	if k == 1 then return ep_t("Destroy the headquarters of ", "Zniszcz siedzibę ")..g end
	if k == 2 then return ep_t("Destroy everything of ", "Zniszcz wszystko ")..g end
	if k == 3 then return ep_t("Defeat all enemies", "Pokonaj wszystkich wrogów") end
	if k == 4 then return ep_t("Take the chosen place", "Zdobądź wskazane miejsce") end
	if k == 5 then return ep_t("Destroy: ", "Zniszcz: ")..c.bn.." "..g end
	if k == 6 then return ep_t("Collect: ", "Zgromadź: ")..c.tn.." "..c.n end
	if k == 7 then return ep_t("Military strength: ", "Siła wojska: ")..c.n end
	if k == 8 then return ep_t("Have a stronger army than ", "Miej wojsko silniejsze od ")..g end
	if k == 9 then return ep_t("Survive ", "Wytrzymaj ")..c.n.." min" end
	if k == 10 then return ep_t("Reach the border of ", "Dotrzyj do ")..g end
	if k == 11 then return ep_t("Ships: ", "Statki: ")..c.n end
	if k == 21 then return ep_t("time runs out: ", "minie ")..c.n.." min" end
	if k == 22 then return ep_t("you lose the building: ", "stracisz budynek: ")..c.bn end
	if k == 23 then return ep_t("you lose the chosen place", "stracisz wskazane miejsce") end
	if k == 24 then
		if ep_swoj(c.g) == logic.pl_getUser() then return ep_t("you lose your headquarters", "stracisz swoją siedzibę") end
		return ep_t("the headquarters falls: player "..(c.g + 1), "siedziba gracza "..(c.g + 1).." zostanie zniszczona")
	end
	return ep_t("goal", "cel")
end
function setupQuests()
	local byly, nr = {}, 0
	for i, c in ipairs(ep_cele) do
		if c.k < 20 then
			local nazwa, typ, x, y = ep_nazwa(c), MAINQUEST, -1, -1
			while byly[nazwa] do nazwa = nazwa.." " end
			byly[nazwa] = true
			if c.s == 1 then typ = SUBQUEST end
			if c.x ~= nil then x, y = c.x, c.y end
			quest_setup(nr, nazwa, typ, x, y, true, {}, nil, ep_spelniony, c, nil, true, {})
			nr = nr + 1
		end
	end
end
function onStarted()
	if epStart then epStart() end
	quest_onStarted()
end
function onLoaded()
	if epLoad then epLoad() end
	quest_onLoaded()
end
function onLogicTick(ticks)
	if epTick then epTick(ticks) end
	if logic.sd_getValue("ep_zwoj") == nil and logic.getTick() >= 10 then
		logic.sd_setValue("ep_zwoj", 1)
		openBriefing()
	end
	if logic.sd_getValue("ep_koniec") ~= nil or logic.getTick() < 50 or questDialogOpen == true then return end	-- the last scroll of the game cannot show itself over an open one
	quest_onLogicTick(ticks)
	local wszystkie, jeden, pierwszy = true, nil, nil
	for i, q in ipairs(quests[MAINQUEST]) do
		if q.active == true then
			if logic.q_isFinished(q.questIndex) == true then jeden = q else
				wszystkie = false
				if pierwszy == nil then pierwszy = q end
			end
		end
	end
	if ep_jeden == true and jeden ~= nil then
		for i, q in ipairs(quests[MAINQUEST]) do
			if q.active == true and logic.q_isFinished(q.questIndex) == false then
				q.active = false
				logic.q_remove(q.questIndex)
			end
		end
		wszystkie = true
	end
	if wszystkie == true then
		logic.sd_setValue("ep_koniec", 1)
		return
	end
	if logic.getTick() > 20 and logic.vi_allBuildingsDestroyed(logic.pl_getUser()) == true then
		logic.sd_setValue("ep_koniec", 1)
		quest_fail(pierwszy.name, MAINQUEST)
		return
	end
	for i, c in ipairs(ep_cele) do
		if c.k > 20 and ep_porazka(i, c) == true then
			logic.sd_setValue("ep_koniec", 1)
			quest_fail(pierwszy.name, MAINQUEST)
			return
		end
	end
end
function openBriefing()
	local t, d, p = ep_t("To win, reach all main goals:", "Aby wygrać, spełnij wszystkie główne cele:"), "", ""
	if ep_jeden == true then t = ep_t("To win, reach one of the main goals:", "Aby wygrać, spełnij jeden z głównych celów:") end
	for i, c in ipairs(ep_cele) do
		local w = "\n- "..ep_nazwa(c)
		if c.k > 20 then p = p..w elseif c.s == 1 then d = d..w else t = t..w end
	end
	if d ~= "" then t = t..ep_t("\n\nOptional goals:", "\n\nCele dodatkowe:")..d end
	if p ~= "" then t = t..ep_t("\n\nYou lose when:", "\n\nPrzegrasz, gdy:")..p end
	if ep_opis ~= "" then
		menu.openBookDialog(ep_opis)
		menu.addPicture("ui_briefing_screen_1_addon")
		menu.addPage(t)
	else
		menu.openBookDialog(t)
		menu.addPicture("ui_briefing_screen_1_addon")
	end
end
function createQuestUi()
	local y = 120
	for typ = MAINQUEST, SUBQUEST do
		local n = 0
		for i, q in ipairs(quests[typ]) do if q.active == true then n = n + 1 end end
		if n > 0 then
			questButtonY[typ] = y
			local r = 0
			while r < n do
				ui.createPicture(BOOKDIALOG, questString[typ].."BackDrop"..r, questPositionX, y + 10 + r * 24, "uiBriefing", 752, 40, 256, 56)
				r = r + 2
			end
			createQuestButtons(quests[typ], typ)
			y = y + 27 + r * 24
		end
	end
	local w = 115
	if y > 275 then
		w = 40
		ui.createPicture(BOOKDIALOG, "DescriptionBackDrop", questPositionX, y + 10, "uiBriefing", 752, 40, 256, 56)
	else
		ui.createPicture(BOOKDIALOG, "DescriptionBackDrop", questPositionX, y + 10, "uiBriefing", 752, 120, 256, 132)
	end
	ui.createLabel(BOOKDIALOG, "Description", questPositionX, y, "!description", "dark_system")
	ui.createTextBlock(BOOKDIALOG, "Text", questPositionX + 5, y + 15, 240, w, "test", "light_system")
	ui.show(BOOKDIALOG, "Text", false)
	questDialogOpen = true
end
function QuestButtonPushed(typ, i)
	local q = quests[typ][i]
	local c, t = q.targetData, q.name
	local ja = logic.pl_getUser()
	if c.x ~= nil then t = t..ep_t("\nThe place is marked on the map.", "\nMiejsce jest zaznaczone na mapie.") end
	if c.k == 6 then t = t..ep_t("\nYou have now: ", "\nMasz teraz: ")..logic.pl_getGoodAmount(ja, c.t) end
	if c.k == 7 then t = t..ep_t("\nYou have now: ", "\nMasz teraz: ")..logic.pl_getMilitaryStrength(ja) end
	if c.k == 8 then t = t..ep_t("\nYour strength: ", "\nTwoja siła: ")..logic.pl_getMilitaryStrength(ja)..ep_t(", theirs: ", ", jego siła: ")..logic.pl_getMilitaryStrength(ep_gracz(c.g)) end
	if c.k == 9 then
		local m = 0
		while (m + 1) * 600 <= logic.getTick() do m = m + 1 end
		t = t..ep_t("\nMinutes passed: ", "\nMinęło minut: ")..m
	end
	if c.k == 11 then t = t..ep_t("\nYou have now: ", "\nMasz teraz: ")..logic.na_getShipCount(ja) end
	ui.setContent(BOOKDIALOG, "Text", t)
	ui.show(BOOKDIALOG, "Text", true)
	QuestHideAllSelectionPictures()
	ui.show(BOOKDIALOG, q.name.."Selected"..i, true)
end
