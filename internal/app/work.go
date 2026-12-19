package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

type workRequest struct {
	slot, index, target int
	client              int
	tech                *resource.Tech
	def                 *resource.Skill
	argument            string
	level               int32
	assisted            bool
	view                inventoryView
	notice              string
}

func (w workRequest) result(success bool, details string) string {
	var flag int32
	if success {
		flag = 1
	}
	return strings.TrimSuffix(Numbers("JgO", flag, w.def.Fields[10]+1), "\n") + protocol.Escape(details) + " \n"
}

func (s *server) workSkill(q request, p *link, v *player, slot, index, target int, tech *resource.Tech, assisted bool) (outcome, []byte) {
	l, defs := &v.login, s.cfg.data.Skills
	skill := l.Skills[slot]
	i, ok := defs.SkillIndex[skill.ID]
	if !ok {
		return handled, nil
	}
	now := int32(q.now.Unix())
	s.expireInventory(p, v, now)
	w := workRequest{slot: slot, index: index, target: target, client: p.login.kind, tech: tech, def: &defs.Skills[i],
		argument: protocol.Unescape(protocol.Field(q.fields, 4)), assisted: assisted,
		level: min(skill.Level, defs.Limit(skill.ID, l.State.MainJob)), view: inventoryView{s.cfg, l, now}}
	var apply func(*player, *workRequest) (string, bool)
	switch tech.Text[1] {
	case "TECH_JudgeItem", "TECH_RepairItem", "TECH_MarkItem":
		apply = s.itemWork
	case "TECH_MergeItem":
		apply = s.produce
	case "TECH_Lumb", "TECH_Hunting", "TECH_Mining", "TECH_Cutting":
		apply = s.gather
	default:
		return handled, nil
	}
	var out string
	timers := v.timers
	if !s.world.EditAssets(v.presence, l, func(*character.Login) bool {
		var valid bool
		out, valid = apply(v, &w)
		if !valid {
			return false
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	}) {
		v.timers = timers
		return failed, nil
	}
	if timers.Fever != 0 && v.timers.Fever == 0 {
		v.walk.extraCost = false
	}
	if w.notice != "" {
		s.nearbyPacket(p.recipient, p, w.notice)
	}
	if v.walk.riding && l.RidingLevel() < 1 {
		out += s.dismount(p, v)
	}
	return handled, []byte(out)
}

func (s *server) workGain(v *player, w *workRequest, rank, weight int32) (int32, character.SkillGain, string, bool) {
	l, d := &v.login, s.cfg.data
	previous := v.timers.Fever
	active := v.timers.Active(&l.State, w.view.now, false)
	var out string
	if previous != 0 && !active {
		out = Numbers("MTg", l.State.FeverHaveTime, 0)
	}
	amount := l.WorkExperience(w.slot, rank, weight, s.cfg.primary.Integer("productskillexprate", 1), active, d.Skills)
	gain, ok := l.AddSkillExperience(w.slot, amount, d.Skills)
	if !ok {
		return 0, gain, "", false
	}
	if gain.LevelChanged {
		if l.Recalculate(d, s.cfg.primary) != nil {
			return 0, gain, "", false
		}
		capacity := max(1, min(30, int(s.cfg.primary.Integer("maxtechlevel", 11))))
		l.RefreshTechs(w.slot, d.Skills, capacity)
		tech, err := techPackets(l, d, capacity, w.client, s.cfg.messages, l.Skills[w.slot].ID)
		if err != nil {
			return 0, gain, "", false
		}
		out += maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2]) + maskedNumbers("UU", 0x800, l.State.DuelPoint) + tech
	}
	if gain.Changed {
		packet, err := skillRange(l, d.Skills, w.slot, w.slot+1)
		if err != nil {
			return 0, gain, "", false
		}
		out += packet
	}
	return amount, gain, out, true
}

func workBonuses(l *character.Login, gain character.SkillGain) (int32, []int32) {
	var mask int32
	var values []int32
	for i, bonus := range gain.Bonuses {
		if bonus != 0 {
			mask |= 0x400 << i
			values = append(values, l.Status.Modifiers[13+i])
		}
	}
	return mask, values
}

func workStatus(l *character.Login, gain character.SkillGain, fame bool) string {
	bonusMask, bonuses := workBonuses(l, gain)
	mask := int32(8) | bonusMask
	values := append([]int32{l.State.ForcePoint}, bonuses...)
	if fame {
		mask |= 0x400000
		values = append(values, l.State.Fame)
	}
	out := maskedNumbers("aPc", mask, values...)
	if bonusMask != 0 {
		out += maskedNumbers("aPc", bonusMask, bonuses...)
	}
	return out
}

func (s *server) consumeCrystal(v *player, view inventoryView) string {
	if len(v.login.Items) <= 7 || v.login.Items[7] == nil {
		return ""
	}
	item := v.login.Items[7]
	if item.Fields[65] > 1 {
		item.Fields[65]--
	} else {
		v.login.Items[7] = nil
	}
	return view.slots(v.inventoryPage, 7)
}

func (s *server) injuryUpdate(v *player, w *workRequest) (string, bool) {
	status, err := characterSummary(&v.login, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))), false)
	if err != nil {
		return "", false
	}
	w.notice = v.parameterPacket(45, 1)
	return maskedNumbers("UU", 0x800, v.login.State.DuelPoint) + w.notice + status, true
}

func (s *server) receiveItemStamp(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.login.State.WhichType != 1 {
		return handled, nil
	}
	l := &v.login
	target := int(protocol.Integer(protocol.Field(q.fields, 1)))
	tool := int(protocol.Integer(protocol.Field(q.fields, 2)))
	if tool < 0 || tool >= len(l.Items) || l.Items[tool] == nil || l.Items[tool].Fields[1] != 26569 ||
		target < 0 || target >= len(l.Items) || l.Items[target] == nil {
		return handled, nil
	}
	return s.stampSlot(p, v, target, int32(q.now.Unix()))
}

func (s *server) stampSlot(p *link, v *player, target int, now int32) (outcome, []byte) {
	l := &v.login
	item := l.Items[target]
	name := item.Text[0]
	if item.Fields[63] != 0 {
		name = item.Text[1]
	}
	if len(name) >= 32 || len(item.Text[4]) >= 32 {
		return failed, nil
	}
	var out string
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		if !item.Stamp(shortField(l.State.Name, 31), shortField(l.State.CDKey, 31)) {
			return false
		}
		message := s.cfg.messages[1064]
		if item.Fields[4]&2 != 0 {
			message = fmt.Sprintf(s.cfg.messages[1063], name, l.State.Name)
		}
		view := inventoryView{s.cfg, l, now}
		out = textPacket("Zd", message) + view.slots(v.inventoryPage, target)
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	}) {
		if out != "" {
			return failed, nil
		}
		return handled, nil
	}
	return handled, []byte(out)
}

func (s *server) itemWork(v *player, w *workRequest) (string, bool) {
	l, a := &v.login, &v.login.State
	slot := w.target + v.inventoryPage*20
	reject := func(id int32) (string, bool) {
		var msg string
		if id != 0 {
			msg = textPacket("Zd", s.cfg.messages[id])
		}
		return msg + w.result(false, "0|0|0|0|0|0|0"), true
	}
	if slot < 0 || slot >= len(l.Items) || l.Items[slot] == nil || w.level < 0 {
		return reject(0)
	}
	item := l.Items[slot]
	f := &item.Fields
	skill := l.Skills[w.slot]
	rank := f[11]
	repair, mark := w.tech.Text[1] == "TECH_RepairItem", w.tech.Text[1] == "TECH_MarkItem"
	cost := max(1, int32(float64(max(1, 100-skill.CostAdjustment))*0.01*float64(rank*10)))
	check := "judgeitemlvcheck"
	switch {
	case mark:
		if f[4]&1 != 0 && item.Text[2] != "" && item.Text[4] != a.CDKey {
			return reject(768)
		}
		if f[63] == 0 {
			return reject(769)
		}
		if f[10] >= 2 {
			return reject(770)
		}
		cost = 10
	case repair:
		check = "repairitemlvcheck"
		if f[63] == 0 {
			return reject(771)
		}
		if category := item.Category(); category < 0 || category == 5 {
			return reject(772)
		}
		kind := itemNumber(w.tech.Text[2])
		if kind == 0 && uint32(f[3]) >= 7 || kind == 1 && uint32(f[3]-7) >= 8 && !s.world.ArmorRepairFallback(f[3]) {
			return reject(773)
		}
		if f[13] == f[65] {
			return reject(774)
		}
	case f[63] != 0:
		return reject(767)
	}
	if a.ForcePoint < cost {
		return reject(775)
	}
	if mark {
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return "", false
		}
		item.Mark(shortField(w.argument, 31), a.CDKey)
		a.ForcePoint -= cost
		return w.view.slots(v.inventoryPage, slot) + workStatus(l, character.SkillGain{}, true) + w.result(true, "0|0|0|0|0|0|0"), true
	}
	petSlot := -1
	if w.assisted {
		petSlot = l.WorkPet(rank, 2, s.cfg.primary.Integer("usepettrainmax", 0) != 0)
	}
	chance := int32(-1)
	if s.cfg.primary.Integer(check, 1) == 0 || rank <= w.level {
		chance = a.WorkChance(skill, w.level, rank, repair, petSlot >= 0)
	}
	success := int32(s.itemRoll(1, 10000)) < chance
	activity := a.WorkFame(w.def, rank, w.level, s.cfg.primary.Integer("maxfame", 200999), success, false, false)
	var out string
	if a.JobAncestry == w.def.Fields[16] {
		var ok bool
		out, ok = s.itemTitles(l)
		if !ok {
			return "", false
		}
	}
	if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
		return "", false
	}
	assist := func() {
		if petSlot < 0 {
			return
		}
		if s.itemRoll(0, 9) == 0 {
			out += s.consumeCrystal(v, w.view)
		}
		if rank < 0 {
			return
		}
		pet := l.Pets[petSlot]
		pet.Fields[10] = max(0, pet.Fields[10]-(rank+1)/2)
		out += maskedNumbers("IsSy "+protocol.Number(int32(petSlot)), 0x20, pet.Fields[10])
	}
	var amount, levelUp, injured int32
	var gain character.SkillGain
	if success {
		if repair {
			assist()
			item.Repair(petSlot >= 0)
		} else {
			f[63] = 1
		}
		out += w.view.slots(v.inventoryPage, slot)
		if !repair && f[16] != 0 {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return "", false
			}
			out += periodicStatus(l)
		}
		var packet string
		var ok bool
		amount, gain, packet, ok = s.workGain(v, w, rank, 1)
		if !ok {
			return "", false
		}
		out += packet
		if gain.LevelChanged {
			levelUp = 1
		}
	}
	a.ForcePoint -= cost
	roll := int32(s.itemRoll(1, 100))
	if repair && roll < w.level/2 {
		injured = 1
		damage := int32(5)
		if success {
			damage = 1
		}
		a.Injury = min(100, a.Injury+damage)
		packet, ok := s.injuryUpdate(v, w)
		if !ok {
			return "", false
		}
		out += packet
	}
	if !repair {
		assist()
	}
	out += workStatus(l, gain, repair)
	return out + w.result(success, fmt.Sprintf("%d|%d|%d|0|0|0|%d", amount, activity, levelUp, injured)), true
}
