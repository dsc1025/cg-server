package game

import (
	"maps"

	"github.com/dsc1025/cg-server/internal/character"
)

type HouseSave struct {
	world   *World
	floor   int32
	objects []Handle[Object]
}

func (w *World) HouseSaving(c Cell) bool {
	return c.Map == 3 && w.houseSaves[c.Floor] != nil
}

func (w *World) houseFloor(p *Presence, a *character.State, now int64, expired bool) int32 {
	if p == nil || a.HouseID <= 0 {
		return 0
	}
	c, ok := w.HouseInstance(a.HouseID, p.Actor.Number())
	if !ok {
		return 0
	}
	if w.houseRoom(a.HouseID)[1] == 0 {
		return c.Floor
	}
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n != nil && n.house != nil && n.house.owns(a) && (expired || int64(n.house.contract.Expires) > now && int64(a.HouseLimit) > now) {
			return c.Floor
		}
	}
	return 0
}

func (w *World) CanPlaceHouse(p *Presence, l *character.Login, c Cell, now int32, pet *character.Pet) bool {
	a := &l.State
	if c.Map != 3 || c.Floor <= 0 || a.HouseLimit <= now || w.HouseSaving(c) || w.houseFloor(p, a, int64(now), false) != c.Floor {
		return false
	}
	actor, ok := w.players.Lookup(p.Actor)
	if !ok || w.byKey[actor.Key] != p || actor.Key.Registration != a.Registration || string(actor.Key.Account) != a.CDKey {
		return false
	}
	r := w.houseRoom(a.HouseID)
	left := min(20, int(r[9])) - len(l.House)
	if pet != nil {
		if pet.Fields[0] != 3 || pet.Fields[56] != 0 || pet.Text[3] != "" && pet.Text[3] != a.CDKey {
			return false
		}
		left = min(5, int(r[10])) - len(l.HousePets)
	}
	for h := range w.ground {
		o, ok := w.Objects.Get(h)
		if !ok || o.Fields[2] != 3 || o.Fields[5] != c.Floor {
			continue
		}
		if pet == nil && o.Fields[0] == 2 || pet != nil && o.Fields[0] == 1 && w.housePet(h, a.CDKey) != nil {
			left--
		}
	}
	return left > 0
}

func (w *World) HouseSnapshot(p *Presence, l *character.Login, now int64, freeze bool) (*character.Login, *HouseSave, bool) {
	floor := w.houseFloor(p, &l.State, now, true)
	if floor == 0 {
		return l, nil, true
	}
	if w.houseSaves[floor] != nil {
		return nil, nil, false
	}
	save := &HouseSave{world: w, floor: floor}
	copyLogin := *l
	copyLogin.House = make(map[int]*character.Item)
	copyLogin.HousePets = make(map[int]*character.Pet)
	maps.Copy(copyLogin.House, l.House)
	maps.Copy(copyLogin.HousePets, l.HousePets)
	i, j := 0, 0
	for _, h := range w.GroundObjects() {
		o, ok := w.Objects.Get(h)
		if !ok || o.Fields[2] != 3 || o.Fields[5] != floor {
			continue
		}
		switch o.Fields[0] {
		case 2:
			for i < 20 && copyLogin.House[i] != nil {
				i++
			}
			g := w.ground[h]
			if i >= 20 || !w.GroundActive(h) || len(g.login.Items) != 1 || g.login.Items[0] == nil || g.login.Items[0] != w.Objects.Appearance(h).Item {
				return nil, nil, false
			}
			item := *g.login.Items[0]
			item.Fields[75], item.Fields[76] = o.Fields[3], o.Fields[4]
			copyLogin.House[i] = &item
		case 1:
			pet := w.housePet(h, l.State.CDKey)
			if pet == nil {
				continue
			}
			for j < 5 && copyLogin.HousePets[j] != nil {
				j++
			}
			if j >= 5 {
				return nil, nil, false
			}
			saved := *pet
			saved.Fields[71], saved.Fields[72] = o.Fields[3], o.Fields[4]
			copyLogin.HousePets[j] = &saved
		default:
			continue
		}
		save.objects = append(save.objects, h)
	}
	if !freeze {
		return &copyLogin, nil, true
	}
	if w.houseSaves == nil {
		w.houseSaves = make(map[int32]*HouseSave)
	}
	w.houseSaves[floor] = save
	return &copyLogin, save, true
}

func (s *HouseSave) Finish(committed bool, notice func(Handle[Object], bool)) {
	if s == nil || s.world.houseSaves[s.floor] != s {
		return
	}
	delete(s.world.houseSaves, s.floor)
	if committed {
		for _, h := range s.objects {
			if notice != nil {
				notice(h, true)
			}
			s.world.ReleaseGround(h)
		}
	}
}
