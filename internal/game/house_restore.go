package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
)

func (w *World) restoreFloor(p *Presence, l *character.Login, now int64) int32 {
	a := &l.State
	if a.HouseID > 1 {
		for _, slot := range w.npcs.entries {
			n := slot.value
			if n != nil && n.house != nil && n.house.owns(a) {
				a.HouseLimit = n.house.contract.Expires
				if int64(a.HouseLimit) > now {
					break
				}
			}
		}
	}
	floor := w.houseFloor(p, a, now, false)
	if floor > 0 || a.HouseID <= 1 || a.HouseLimit < 0 || int64(a.HouseLimit) > now {
		return floor
	}
	old, home := w.houseRoom(a.HouseID), w.houseRoom(1)
	if old == nil || old[1] == 0 || home == nil || home[1] != 0 {
		return 0
	}
	c, ok := w.HouseInstance(1, p.Actor.Number())
	if !ok || !w.Objects.contains(c) || w.HouseSaving(c) {
		return 0
	}
	var migration houseMigration
	if !w.planHouseLayout(&migration.layout, c, l, nil, false) {
		return 0
	}
	w.commitHouse(&migration, l)
	a.HouseID, a.HouseLimit = 1, 0
	return c.Floor
}

func (w *World) restoreHousePet(l *character.Login, src *character.Pet, c Cell, now int32, cfg config.Primary) (Handle[Object], bool) {
	var zero Handle[Object]
	pet := *src
	for i, item := range pet.Equipment {
		if item != nil {
			copyItem := *item
			pet.Equipment[i] = &copyItem
		}
	}
	f := &pet.Fields
	f[3], f[4], f[5], f[6] = 3, c.Floor, c.X, c.Y
	f[71], f[72] = c.X, c.Y
	owner := *l
	owner.Pets = map[int]*character.Pet{0: &pet}
	if owner.RecalculatePet(0, w.Objects.data, cfg) != nil {
		return zero, false
	}
	g := &groundAsset{}
	g.login.Pets = owner.Pets
	if !w.editAssets([]assetOwner{{ground: true, presence: &g.presence, login: &g.login}}, func() bool { return true }) {
		return zero, false
	}
	h, ok := w.Objects.Add(Object{Fields: [12]int32{1, int32(g.presence.Pets[0].Number()), 3, f[5], f[6], c.Floor, 10: now, 11: now >> 31}})
	if !ok {
		for _, i := range g.presence.Items {
			w.items.Release(i)
		}
		w.pets.Release(g.presence.Pets[0])
		return zero, false
	}
	w.trackGround(h, g)
	if !w.Objects.SetAppearance(h, Appearance{Pet: &pet}) {
		w.ReleaseGround(h)
		return zero, false
	}
	return h, true
}

func (w *World) RestoreHouse(p *Presence, l *character.Login, now int32, cfg config.Primary, notice func(Handle[Object], bool)) bool {
	if p == nil || l.State.HouseID <= 0 {
		return true
	}
	floor := w.restoreFloor(p, l, int64(now))
	if floor <= 0 || w.houseSaves[floor] != nil {
		return false
	}
	room := w.houseRoom(l.State.HouseID)
	entrance := Cell{3, floor, room[7], room[8]}
	var layout houseLayout
	if !w.planHouseLayout(&layout, entrance, l, nil, false) {
		return false
	}
	ok := true
	for _, pets := range []bool{false, true} {
		var placed []Handle[Object]
		limit := 20
		if pets {
			limit = 5
		}
		success := true
		for i := 0; i < limit; i++ {
			var h Handle[Object]
			if pets {
				pet := l.HousePets[i]
				if pet == nil {
					continue
				}
				if !w.Objects.contains(Cell{3, floor, pet.Fields[71], pet.Fields[72]}) {
					success = false
					break
				}
				h, success = w.restoreHousePet(l, pet, layout.pets[i], now, cfg)
			} else {
				item := l.House[i]
				if item == nil {
					continue
				}
				if !w.Objects.contains(Cell{3, floor, item.Fields[75], item.Fields[76]}) {
					success = false
					break
				}
				h, success = w.PlaceBox(layout.items[i], item, now)
			}
			if !success {
				break
			}
			placed = append(placed, h)
		}
		if !success {
			for _, h := range placed {
				w.ReleaseGround(h)
			}
			ok = false
			continue
		}
		if pets {
			clear(l.HousePets)
		} else {
			clear(l.House)
		}
		if notice != nil {
			for _, h := range placed {
				notice(h, false)
			}
		}
	}
	return ok
}
