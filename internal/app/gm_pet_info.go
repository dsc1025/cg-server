package app

import (
	"fmt"
	"strings"
)

func (c *gmCall) petUpdate() string {
	args := strings.Fields(c.args)
	cfg, l := c.s.cfg, &c.v.login
	tech := c.name == "setpettech"
	count, invalid := 2, "invalid pet slot, experience or character state"
	if tech {
		count, invalid = 3, "invalid pet slot, skill slot or technique"
	}
	if len(args) != count || cfg.data == nil || tech && cfg.data.Skills == nil {
		return c.fail(invalid)
	}
	var values [3]int32
	for i, arg := range args {
		n, ok := gmNumber(arg)
		if !ok {
			return c.fail(invalid)
		}
		values[i] = n
	}
	slot, n, id := int(values[0]), values[1], values[2]
	if slot >= 5 || tech && n >= 10 {
		return c.fail(invalid)
	}
	pet := l.Pets[slot]
	if pet == nil {
		return c.fail("empty pet slot")
	}
	c.target += fmt.Sprintf(" pet_slot=%d", slot)
	if tech {
		if _, ok := cfg.data.Skills.TechIndex[id]; !ok {
			return c.fail("unknown technique")
		}
		c.target += fmt.Sprintf(" skill_slot=%d tech=%d->%d", n, pet.Skills[n], id)
		pet.SetTechnique(int(n), id)
		out, err := petSkills(l, slot, cfg.data, c.s.itemRoll)
		if err != nil {
			return c.fail("skill updated but refresh failed")
		}
		return out + textPacket("Zd", "GM command completed.")
	}
	c.target += fmt.Sprintf(" exp=%d->%d", pet.Fields[41], n)
	pet.Fields[41] = n
	out, err := petSummary(l, slot, cfg.data, max(1, int(cfg.primary.Integer("maxlevel", 130))))
	if err != nil {
		c.result = "experience set with refresh failure"
	}
	return out + textPacket("Zd", fmt.Sprintf("Pet slot %d experience set to %d. %s", slot, n, c.result))
}

func (c *gmCall) infoSlot(limit int) (int, bool) {
	if c.args == "" {
		return 0, limit > 0
	}
	n, ok := gmNumber(c.args)
	return int(n), ok && int(n) < limit
}

func (c *gmCall) techInfo() string {
	l, d := &c.v.login, c.s.cfg.data
	slot, ok := c.infoSlot(len(l.Skills))
	if !ok {
		return c.fail("invalid skill slot")
	}
	if d == nil || d.Skills == nil {
		return c.fail("technique data unavailable")
	}
	var out strings.Builder
	shown := 0
	for i, id := range l.Skills[slot].Techs {
		index, found := d.Skills.TechIndex[id]
		if !found {
			continue
		}
		out.WriteString(textPacket("Zd", fmt.Sprintf("%d : %s", i, d.Skills.Techs[index].Text[0])))
		shown++
	}
	c.target += fmt.Sprintf(" skill_slot=%d shown=%d", slot, shown)
	return out.String() + textPacket("Zd", fmt.Sprintf("Techniques listed: %d.", shown))
}

func (c *gmCall) petInfo() string {
	slot, ok := c.infoSlot(5)
	if !ok {
		return c.fail("invalid pet slot")
	}
	c.target += fmt.Sprintf(" pet_slot=%d", slot)
	v := c.v
	pet := v.login.Pets[slot]
	if pet == nil {
		return c.fail("empty pet slot")
	}
	number := -1
	for _, h := range v.presence.Pets {
		owned, ok := c.s.world.Pet(h)
		if ok && owned.Owner == v.presence.Actor && !owned.Bank && owned.Slot == slot && owned.Pet == pet {
			number = h.Number()
			break
		}
	}
	if number < 0 || pet.Fields[0] != 3 {
		return c.fail("pet status unavailable")
	}
	f, st := &pet.Fields, &pet.Status
	a, b, m, e := st.Attributes, st.Values, st.Modifiers, st.Elements
	g := uint32(f[45])
	var out strings.Builder
	line := func(format string, args ...any) { out.WriteString(textPacket("Zd", fmt.Sprintf(format, args...))) }
	line("name:%s i:%d B:%d BB:%d LV:%d EXP:%d MakeSeq:%d", pet.Text[0], number, f[1], f[2], f[8], f[41], v.login.State.PetSequences[slot])
	line("HP/MHP:%d/%d FP/MFP:%d/%d Inj:%d Map:%d Fl:%d X:%d Y:%d Dir:%d", f[9], b[0], f[10], b[1], f[38], f[3], f[4], f[5], f[6], f[7])
	line("Vi:%d St:%d Tg:%d Dx:%d Mag:%d", f[11]/100, f[12]/100, f[13]/100, f[14]/100, f[15]/100)
	line("fVi:%d fSt:%d fTg:%d fDx:%d fRec:%d fMag:%d", a[0], a[1], a[2], a[3], st.BaseRecovery, a[4])
	line("Atk:%d Def:%d Rec:%d Agility:%d Mag:%d", b[2], b[3], b[6], b[4], b[5])
	line("AlVit:%d AlStr:%d AlTgh:%d AlQui:%d AlMgc:%d", g>>24&63, g>>18&63, g>>12&63, g>>6&63, g&63)
	line("Cri:%d Cnt:%d ItmLim:%d Tribe:%d", f[28], f[29], f[32], f[17])
	line("wCri:%d wCnt:%d wHit:%d wAv:%d", m[3], m[4], m[5], m[6])
	line("DeadC:%d DamageC:%d KillPetC:%d", f[34], f[35], f[36])
	line("AtE:%d AtWat:%d AtF:%d AtWnd:%d", e[0], e[1], e[2], e[3])
	line("ModLoyalty: [%d] VariableLoyalty:[%d] Slot:[%d] PetGetLv: [%d] Rare[%d] PetRank[%d] LevelupRandomPattern[%d] PetId[%d] FixLoyalty[%d]", f[50], f[51], f[52], f[53], f[54], f[67], f[68], f[69], pet.Loyalty)
	line("Pet slot %d listed.", slot)
	return out.String()
}
