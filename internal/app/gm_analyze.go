package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/storage"
)

func (c *gmCall) analyze() string {
	b, live := c.s.world.Battle(c.v.battle)
	if !live || !c.v.walk.battle {
		return c.fail("not in battle")
	}
	if b.Type == 3 {
		b, live = c.s.world.Battle(b.Observed)
	}
	pos, ok := c.infoSlot(20)
	if !live || !ok {
		return c.fail("invalid battle position")
	}
	side := 0
	if pos >= 9 {
		side = 1
	}
	for i := 0; i < 10; i++ {
		e := &b.Roster[side][i]
		if int(e.Fields[0])+10*int(e.Fields[1]) == pos && e.Actor.Number >= 0 {
			c.target += fmt.Sprintf(" position=%d character=%d", pos, e.Actor.Number)
			return c.analyzeActor(pos, &e.Actor)
		}
	}
	return c.fail("empty battle position")
}

type gmAttributes struct {
	name              string
	fields            [73]int32
	status            character.Status
	petFlag, bossFlag int32
}

func (c *gmCall) attributes(a *game.BattleActor) (gmAttributes, bool) {
	var view gmAttributes
	f, st := &view.fields, &view.status
	switch {
	case a.Player != nil:
		l := a.Player
		view.name, *st = l.State.Name, l.Status
		for _, i := range []int{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 28, 29, 30, 31, 32, 34, 35, 36, 38, 41, 50, 51, 52, 60} {
			f[i], _ = fieldNumber(storage.PlayerInteger(&l.State, i))
		}
	case a.Pet != nil:
		view.name, *st, *f = a.Pet.Text[0], a.Pet.Status, a.Pet.Fields
	case a.Spawn != nil && a.Spawn.BattleEnemy != nil:
		s := a.Spawn
		defs := c.s.cfg.data.Enemies
		if defs == nil || uint(s.Index) >= uint(len(defs.Enemies)) {
			return view, false
		}
		d := &defs.Enemies[s.Index]
		if uint(d.Base) >= uint(len(defs.Bases)) {
			return view, false
		}
		base := &defs.Bases[d.Base].Fields
		view.name = a.Enemy.Name
		f[1], f[2], f[32], st.Tribe = base[29], base[29], 28, base[3]
		f[0], f[8], f[9], f[10], f[41] = 2, a.Enemy.Level, a.Enemy.HP, a.Enemy.FP, s.Experience
		copy(f[11:16], s.Initial.Attributes[:])
		f[28], f[29], f[30], f[31] = base[26], base[27], base[12], base[13]
		f[54], f[56], view.petFlag, view.bossFlag = base[24], s.Initial.Rank, d.Fields[10], d.Fields[41]
		st.Attributes, st.Values, st.Elements = s.Initial.Attributes, s.Values, a.Elements
		copy(st.Modifiers[3:7], f[28:32])
	default:
		return view, false
	}
	return view, true
}

func (c *gmCall) analyzeActor(pos int, a *game.BattleActor) string {
	view, ok := c.attributes(a)
	if !ok {
		return c.fail("battle attributes unavailable")
	}
	name, st, f, petFlag, bossFlag := view.name, &view.status, &view.fields, view.petFlag, view.bossFlag
	attr, v, m, e := st.Attributes, st.Values, st.Modifiers, st.Elements
	var out strings.Builder
	line := func(format string, args ...any) { out.WriteString(textPacket("Zd", fmt.Sprintf(format, args...))) }
	line("**************< Analyze >********************")
	line("Name:%s LV:%d EXP:%d HP/MHP:%d/%d FP/MFP:%d/%d", prepared(name, 32), f[8], f[41], f[9], v[0], f[10], v[1])
	line("Vi:%d St:%d Tg:%d Dx:%d Mag:%d", f[11]/100, f[12]/100, f[13]/100, f[14]/100, f[15]/100)
	line("fVi:%d fSt:%d fTg:%d fDx:%d fRec:%d fMag:%d", attr[0], attr[1], attr[2], attr[3], st.BaseRecovery, attr[4])
	line("Atk:%d Def:%d Rec:%d Agility:%d Mag:%d", v[2], v[3], v[6], v[4], v[5])
	line("Cri:%d Cnt:%d HitRate:%d Avoid:%d", f[28], f[29], f[30], f[31])
	line("wCri:%d wCnt:%d wHit:%d wAv:%d", m[3], m[4], m[5], m[6])
	line("AtE:%d AtWat:%d AtF:%d AtWnd:%d", e[0], e[1], e[2], e[3])
	switch f[0] {
	case 1:
		line("Job:%d JobRank:%d JobAncestry:%d Charm:%d", f[50], f[51], f[52], f[60])
	case 3:
		line("Rare:%d PetRank:%d", f[54], f[67])
	case 2:
		line("Rare:%d PetRank:%d PetFlg:%d BossFlg:%d", f[54], f[56], petFlag, bossFlag)
		if owned, ok := c.s.world.Item(a.Spawn.Items[23]); ok && owned.Item != nil {
			it := owned.Item
			idx := 0
			if it.Fields[63] != 0 {
				idx = 1
			}
			line("StealItem:%s ItemRank=%d", prepared(it.Text[idx], 32), it.Fields[11])
		}
	}
	line("Analyze position=%d kind=%d LV:%d HP:%d", pos, f[0], f[8], f[9])
	return out.String()
}
