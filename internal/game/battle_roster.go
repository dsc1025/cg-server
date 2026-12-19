package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
)

type BattleActor struct {
	ExperienceCredit                                  int32
	enemyDeaths, enemyDefeats                         int32
	creditTag                                         int32
	enemyGold, enemyExp                               int32
	extorted                                          bool
	SkillExperience                                   int32
	FlyTo                                             *resource.LoginPoint
	resistances                                       [6]int32
	enemyTechs                                        [10]int32
	injury                                            int32
	injuryDirty                                       bool
	riding                                            *ridingResources
	overkill, damageCount                             int32
	OriginalTech                                      [2]int32
	SuitCost                                          int32
	PassCount, CommandCount                           int32
	ReservePass                                       [5]int32
	reserveRewards                                    [5]petParticipation
	inputToggle                                       bool
	Spawn                                             *BattleSpawn
	Treatment, TreatedElement                         int32
	Tribe, EffectiveTribe, Job, DefaultPet            int32
	Elements                                          [4]int32
	Accuracy, Evasion, Counter                        int32
	Modifiers                                         [8]int32
	Values                                            [7]int32
	Critical                                          int32
	modified                                          bool
	PendingStatus, PendingRate, LastTarget, TypeState int32
	copyTurns                                         int32
	treatmentImage                                    int32
	ActionFlags                                       uint32
	SelectedSuit                                      [2]int
	Mount                                             *BattleActor
	Session                                           session.ID
	AI                                                int32
	PreviousRule                                      int
	TwoActions                                        bool
	Number, Owner                                     int
	Player                                            *character.Login
	Pet                                               *character.Pet
	Enemy                                             BattleView
	Flags                                             uint32
	State, Cost                                       int32
	Commands                                          [2]resource.Command
}

func (a *BattleActor) view(defs *resource.Enemies) (BattleView, uint32) {
	v, flags := a.baseView(defs)
	if a.modified {
		v.Agility = a.Values[4]
	}
	return v, flags
}

func (a *BattleActor) baseView(defs *resource.Enemies) (BattleView, uint32) {
	if a.Player != nil {
		v := PlayerBattleView(a.Player)
		if a.TypeState != 0 {
			v.Image = character.EquipmentImage(a.treatmentImage, a.Player.Items)
		}
		return v, a.Player.State.DataFlags1
	}
	if a.Pet != nil {
		return PetBattleView(a.Pet, defs), a.Pet.Flags
	}
	return a.Enemy, a.Flags
}

type BattleEntry struct {
	Exiting bool
	Actor   BattleActor
	Fields  [76]int32
}

func (e *BattleEntry) reset() {
	*e = BattleEntry{Actor: BattleActor{Number: -1, Owner: -1}}
	for _, i := range [...]int{0, 1, 10, 46, 47, 73, 74, 75} {
		e.Fields[i] = -1
	}
}

func (b *BattleRuntime) Entry(number int) *BattleEntry {
	if number < 0 {
		return nil
	}
	for side := range b.Roster {
		for i := range b.Roster[side] {
			e := &b.Roster[side][i]
			if e.Actor.Number == number {
				return e
			}
		}
	}
	return nil
}

func (b *BattleRuntime) DetachPlayer(number int) bool {
	e := b.Entry(number)
	if e == nil || e.Actor.Player == nil || b.executing {
		return false
	}
	if !b.ClearSubstitute(&e.Actor) {
		return false
	}
	e.Actor.EndRidingBattle()
	if b.loot != nil {
		for i := range b.loot.assigned {
			if &b.Roster[0][i] == e {
				b.loot.discard(i)
				break
			}
		}
	}
	if b.guardians != nil {
		for slot := 0; slot < 5; slot++ {
			if &b.Roster[e.Fields[1]][slot] == e {
				b.guardians.entries[e.Fields[1]][slot] = guildEntry{chances: [4]int32{-1, -1, -1, -1}}
				break
			}
		}
	}
	for i := 5; i < 10; i++ {
		p := &b.Roster[e.Fields[1]][i]
		if p.Actor.Pet != nil && p.Actor.Owner == number || e.Actor.Mount != nil && p.Fields[0] >= 100 && &b.Roster[e.Fields[1]][i-5] == e {
			p.reset()
		}
	}
	e.reset()
	return true
}

func (b *BattleRuntime) AtPosition(pos int) *BattleEntry {
	if pos == 50 || pos == 51 {
		e := &b.Roster[pos-50][10]
		if e.Actor.Number >= 0 {
			return e
		}
		return nil
	}
	if pos < 0 || pos >= 20 {
		return nil
	}
	for i := 0; i < 10; i++ {
		e := &b.Roster[pos/10][i]
		if e.Actor.Number >= 0 && int(e.Fields[0]) == pos%10 {
			return e
		}
	}
	return nil
}

func (b *BattleRuntime) Insert(side, preferred int, a BattleActor) (int, int) {
	return b.insert(side, preferred, a, 0)
}

func (b *BattleRuntime) insert(side, preferred int, a BattleActor, enemyOffset int) (int, int) {
	if b.roll == nil || side < 0 || side > 1 || a.Number < 0 || b.Entry(a.Number) != nil {
		return -1, 6
	}
	view, _ := a.view(nil)
	start, end, offset := 0, 5, 0
	switch view.Kind {
	case 1:
		if b.SideKind[side] != 0 || a.Player == nil || a.Pet != nil {
			return -1, 5
		}
		if a.Player.State.Position == 1 {
			offset = 5
		}
	case 2:
		if b.SideKind[side] != 1 || a.Pet != nil || a.Player != nil {
			return -1, 5
		}
		if preferred < 0 || preferred >= 10 {
			return -1, 6
		}
		start, end = preferred, 10
		offset = enemyOffset
	case 3:
		if b.SideKind[side] != 0 || a.Pet == nil || a.Player != nil {
			return -1, 5
		}
		for start < 5 && b.Roster[side][start].Actor.Number != a.Owner {
			start++
		}
		if start == 5 || a.Owner < 0 {
			return -1, 6
		}
		pos := int(b.Roster[side][start].Fields[0])
		start += 5
		end = start + 1
		offset = (pos+5)%10 - start
	default:
		return -1, 5
	}
	for i := start; i < end; i++ {
		e := &b.Roster[side][i]
		if e.Actor.Number >= 0 {
			continue
		}
		pos := i + offset
		if b.AtPosition(side*10+pos) != nil {
			return -1, 4
		}
		e.reset()
		e.Fields[0], e.Fields[1] = int32(pos), int32(side)
		if pos < 5 {
			e.Fields[4] = 1
		}
		a.State, a.Cost, a.PreviousRule = 1, -1, -1
		a.SelectedSuit = [2]int{-1, -1}
		a.OriginalTech = [2]int32{-1, -1}
		for j := range a.Commands {
			a.Commands[j] = resource.Command{Action: -1, Target: -1, Tech: -1}
		}
		e.Actor = a
		if a.Player != nil && !b.enterGuild(side, i) {
			e.reset()
			return -1, 6
		}
		return i, 0
	}
	return -1, 4
}

func (b *BattleRuntime) Snapshot(side int, defs *resource.Enemies) (resource.Battle, bool) {
	if b.roll == nil || side < 0 || side > 1 {
		return resource.Battle{}, false
	}
	state := resource.Battle{Side: side, Round: b.Round, Counters: b.Counters, Markers: [2]int32{b.barriers[0].tech, b.barriers[1].tech}, Time: uint32(b.Now), Flags: b.MagicFlags, Blocks: b.MagicDuration}
	for team := range b.Roster {
		for slot := range state.Members[team] {
			e := &b.Roster[team][slot]
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			v, flags := a.view(defs)
			m := &state.Members[team][slot]
			m.Valid, m.Active, m.Extended = true, true, true
			m.Kind, m.Flags, m.HP, m.MaxHP = v.Kind, flags, v.HP, v.MaxHP
			m.Action, m.Tech, m.State = a.Commands[0].Action, a.Commands[0].Tech, a.State
			m.Weapon, m.Image, m.Position = v.Weapon, v.Image, e.Fields[0]+10*e.Fields[1]
			copy(m.Status[:], e.Fields[65:71])
			copy(m.Extra[:], e.Fields[59:65])
			m.Extra[6] = e.Fields[71]
		}
	}
	return state, true
}
