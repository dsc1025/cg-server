package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

type duelVitals struct{ hp, fp, injury, maxFP int32 }
type duelBackup struct {
	player          duelVitals
	fever           int32
	active, riding  bool
	remaining, cost int32
	pets            [5]struct {
		pet    *character.Pet
		mode   int32
		vitals duelVitals
	}
}

func (v *player) enterDuel(now int32) string {
	l := &v.login
	a := &l.State
	save := &duelBackup{player: duelVitals{a.HP, a.ForcePoint, a.Injury, l.Status.Values[1]}, riding: v.walk.riding, remaining: v.walk.remaining, cost: v.walk.cost}
	v.duel = save
	previous := v.timers.Fever
	save.active = v.timers.Active(a, now, false)
	v.timers.Stop(a, now)
	out := ""
	if previous != 0 {
		out = Numbers("MTg", a.FeverHaveTime, 0)
	}
	save.fever = a.FeverHaveTime
	a.FeverHaveTime = 0x2a30
	a.HP = max(0, l.Status.Values[0])
	l.Status.Values[1] /= 2
	a.ForcePoint = max(0, l.Status.Values[1])
	out += Numbers("MTg", a.FeverHaveTime, 0) + maskedNumbers("aPc", 16, l.Status.Values[1])
	for slot := range save.pets {
		pet := l.Pets[slot]
		if pet == nil || pet.Flags&1 != 0 {
			continue
		}
		p := &save.pets[slot]
		f := &pet.Fields
		p.pet, p.mode = pet, f[70]
		if p.mode&15 == 0 {
			continue
		}
		p.vitals = duelVitals{f[9], f[10], f[38], pet.Status.Values[1]}
		pet.Status.Values[1] /= 2
		f[9], f[10] = pet.Status.Values[0], pet.Status.Values[1]
		out += maskedNumbers("IsSy "+protocol.Number(int32(slot)), 0x1000060, f[10], pet.Status.Values[1], f[70])
	}
	return out
}

func (v *player) restoreDuel(now int32) {
	save := v.duel
	if save == nil {
		return
	}
	v.duel = nil
	a := &v.login.State
	p := save.player
	a.HP, a.ForcePoint, a.Injury = p.hp, min(p.fp, p.maxFP), p.injury
	v.login.Status.Values[1] = p.maxFP
	a.FeverHaveTime = save.fever
	if save.active {
		v.timers.Active(a, now, true)
	}
	v.walk.riding, v.walk.remaining, v.walk.cost = save.riding, save.remaining, save.cost
	for i, p := range save.pets {
		if p.pet == nil || v.login.Pets[i] != p.pet {
			continue
		}
		f := &p.pet.Fields
		f[70] = p.mode
		if p.mode&15 != 0 {
			f[9], f[10], f[38] = p.vitals.hp, p.vitals.fp, p.vitals.injury
			p.pet.Status.Values[1] = p.vitals.maxFP
		}
	}
}

func (v *player) duelSnapshot(now int32) *player {
	copyPlayer := *v
	source := game.RidingSnapshot(v.battle, &v.login)
	backup := *v.duel
	copyPlayer.duel = &backup
	copyPlayer.login.Pets = make(map[int]*character.Pet, len(v.login.Pets))
	for i, p := range v.login.Pets {
		if p == nil {
			continue
		}
		pet := *source.Pets[i]
		copyPlayer.login.Pets[i] = &pet
		if i >= 0 && i < len(backup.pets) && backup.pets[i].pet == p {
			backup.pets[i].pet = &pet
		}
	}
	copyPlayer.restoreDuel(now)
	return &copyPlayer
}

func snapshotDurability(items []*character.Item) {
	for _, item := range items {
		if item != nil {
			item.Fields[71] = item.Fields[65]
		}
	}
}
