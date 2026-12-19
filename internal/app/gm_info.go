package app

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) infoTarget(n int) (gmAttributes, int32, string) {
	w := c.s.world
	var a game.BattleActor
	var seq int32
	if id, ok := w.CharacterSession(n); ok {
		if v := c.s.saves.players[id]; v != nil && v.presence != nil && v.presence.Actor.Number() == n {
			a.Player = &v.login
		}
	} else if pet, ok := w.PetByNumber(n); ok {
		if pet.Pet == nil || pet.Pet.Fields[0] != 3 {
			return gmAttributes{}, 0, "pet status unavailable"
		}
		a.Pet = pet.Pet
		if owner, ok := w.Player(pet.Owner); ok && !pet.Bank && uint(pet.Slot) < 5 {
			if v := c.s.saves.players[owner.Session]; v != nil {
				seq = v.login.State.PetSequences[pet.Slot]
			}
		}
	} else if npc, enemy := w.NPCByNumber(n); npc != nil {
		a.Player = &character.Login{State: npc.State}
	} else if enemy != nil {
		view, valid := c.attributes(enemy)
		if !valid {
			return view, 0, "enemy status unavailable"
		}
		return view, 0, ""
	}
	view, ok := c.attributes(&a)
	if !ok {
		return view, 0, "character unavailable"
	}
	return view, seq, ""
}

func (c *gmCall) info() string {
	n := c.v.presence.Actor.Number()
	if c.args != "" {
		digits := strings.TrimLeft(c.args, " \t\r\n")
		end := 0
		if len(digits) > 0 && (digits[0] == '+' || digits[0] == '-') {
			end++
		}
		start := end
		for end < len(digits) && digits[end] >= '0' && digits[end] <= '9' {
			end++
		}
		n = 0
		if end > start {
			value, err := strconv.ParseInt(digits[:end], 10, 32)
			n = int(value)
			if err != nil || n < 0 {
				n = -1
			}
		}
	}
	view, seq, reason := c.infoTarget(n)
	if reason == "character unavailable" {
		c.result = reason
		return textPacket("Zd", c.s.cfg.messages[582])
	}
	if reason != "" {
		return c.fail(reason)
	}
	c.target = fmt.Sprintf("character=%d", n)
	f, st := &view.fields, &view.status
	a, v, m, e := st.Attributes, st.Values, st.Modifiers, st.Elements
	tribe := st.Tribe
	first := fmt.Sprintf("name:%s i:%d B:%d BB:%d LV:%d EXP:%d", prepared(view.name, 32), n, f[1], f[2], f[8], f[41])
	if f[0] == 3 {
		first += fmt.Sprintf(" MakeSeq:%d", seq)
		tribe = f[17]
	}
	lines := []string{first,
		fmt.Sprintf("HP/MHP:%d/%d FP/MFP:%d/%d Inj:%d Map:%d Fl:%d X:%d Y:%d Dir:%d", f[9], v[0], f[10], v[1], f[38], f[3], f[4], f[5], f[6], f[7]),
		fmt.Sprintf("Vi:%d St:%d Tg:%d Dx:%d Mag:%d", f[11]/100, f[12]/100, f[13]/100, f[14]/100, f[15]/100),
		fmt.Sprintf("fVi:%d fSt:%d fTg:%d fDx:%d fRec:%d fMag:%d", a[0], a[1], a[2], a[3], st.BaseRecovery, a[4]),
		fmt.Sprintf("Atk:%d Def:%d Rec:%d Agility:%d Mag:%d", v[2], v[3], v[6], v[4], v[5]),
		fmt.Sprintf("Cri:%d Cnt:%d ItmLim:%d Tribe:%d", f[28], f[29], f[32], tribe),
		fmt.Sprintf("wCri:%d wCnt:%d wHit:%d wAv:%d luck:%d", m[3], m[4], m[5], m[6], m[0]),
		fmt.Sprintf("DeadC:%d DamageC:%d KillPetC:%d", f[34], f[35], f[36]),
		fmt.Sprintf("AtE:%d AtWat:%d AtF:%d AtWnd:%d", e[0], e[1], e[2], e[3])}
	if f[0] == 1 {
		lines = c.ownerInfo(lines)
	}
	for i, line := range lines {
		var color int32
		if i == 0 || i == 2 || i == 4 || i == 7 {
			color = 4
		}
		c.s.sendSelection(c.p, []byte(gmChat(line, color)))
		if c.p.entry.Closing {
			return c.fail("character listing incomplete")
		}
	}
	return ""
}

func (c *gmCall) ownerInfo(lines []string) []string {
	l := &c.v.login
	a, m := &l.State, l.Status.Modifiers
	var job, family string
	if d := c.s.cfg.data.Skills; d != nil {
		if i, ok := d.JobIndex[a.MainJob]; ok && uint(i) < uint(len(d.Jobs)) {
			job = d.Jobs[i].Names[0]
		}
		for _, row := range d.Ancestry {
			if row.Fields[0] == a.JobAncestry {
				family = row.Name
				break
			}
		}
	}
	lines = append(lines, fmt.Sprintf("Fame: [%d] GetFame:[%d] Job: [%d:%s] JobRank[%d] JobAncestry[%d:%s], Adm[%d] Rss[%d] Metamo[%d] Tohelos[%d]", a.Fame, a.FameGetValue, a.MainJob, prepared(job, 64), a.JobRank, a.JobAncestry, prepared(family, 64), m[16], m[17], 0, c.v.area.Override8A4))
	for i, pets := range []map[int]*character.Pet{l.Pets, l.BankPets} {
		var names [5]string
		for slot := range names {
			if pet := pets[slot]; pet != nil {
				names[slot] = prepared(pet.Text[0], 32)
			}
		}
		lines = append(lines, []string{"Pet", "PoolPet"}[i]+": ["+strings.Join(names[:], "] [")+"]")
	}
	x := a.MonsterCloseness
	return append(lines, fmt.Sprintf(c.s.cfg.messages[2001], a.GuildID, a.TitleID, a.Sequence, x[0], x[1], x[2], a.SortType))
}
