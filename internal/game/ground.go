package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"maps"
	"slices"
)

type groundAsset struct {
	floor    *resource.Map
	sequence int32
	mail     *PetMailRequest
	presence Presence
	login    character.Login
	eat      int32
}

func (w *World) trackGround(h Handle[Object], entry *groundAsset) {
	if obj, ok := w.Objects.Get(h); ok {
		c := obj.Cell()
		entry.floor = w.Objects.data.FindMap(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)})
		if entry.floor != nil {
			entry.sequence = entry.floor.Sequence
		}
	}
	if w.ground == nil {
		w.ground = make(map[Handle[Object]]*groundAsset)
	}
	w.ground[h] = entry
}

func (w *World) GroundActive(h Handle[Object]) bool {
	g := w.ground[h]
	obj, ok := w.Objects.Get(h)
	if !ok || g == nil || g.floor == nil {
		return false
	}
	c := obj.Cell()
	m := w.Objects.data.FindMap(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)})
	return m == g.floor && m.Sequence == g.sequence
}

func (w *World) FrozenGround(h Handle[Object]) bool {
	o, ok := w.Objects.Get(h)
	return ok && w.HouseSaving(o.Cell())
}

func (w *World) GroundPet(h Handle[Object]) *character.Pet {
	if !w.GroundActive(h) || w.FrozenGround(h) {
		return nil
	}
	g := w.ground[h]
	pet := g.login.Pets[0]
	if g.mail != nil || pet == nil || pet.Fields[0] != 3 || pet.Fields[56] != 0 || pet.Fields[70] == 3 || w.Objects.Appearance(h).Pet != pet {
		return nil
	}
	return pet
}

func (w *World) EditGroundPet(p *Presence, l *character.Login, h Handle[Object], edit func(*character.Login, *character.Pet, *int32) bool) bool {
	pet := w.GroundPet(h)
	if pet == nil || edit == nil {
		return false
	}
	g := w.ground[h]
	eat := g.eat
	owners := []assetOwner{{presence: p, login: l}, {presence: &g.presence, login: &g.login, ground: true}}
	if !w.editAssets(owners, func() bool { return edit(&g.login, pet, &eat) }) {
		return false
	}
	g.eat = eat
	return true
}

func (w *World) GroundItem(h Handle[Object]) *character.Item {
	g := w.ground[h]
	o, ok := w.Objects.Get(h)
	if !ok || o.Fields[0] != 2 || !w.GroundActive(h) || len(g.presence.Items) != 1 || len(g.login.Items) != 1 {
		return nil
	}
	id := g.presence.Items[0]
	item, ok := w.items.Lookup(id)
	if !ok || id.Number() != int(o.Fields[1]) || item.Owner != (Handle[Actor]{}) || item.Item != g.login.Items[0] || item.Item != w.Objects.Appearance(h).Item {
		return nil
	}
	return item.Item
}

func (w *World) GroundObjects() []Handle[Object] {
	return slices.SortedFunc(maps.Keys(w.ground), func(a, b Handle[Object]) int { return a.Number() - b.Number() })
}

func (w *World) DropGold(c Cell, amount, now int32) (Handle[Object], bool) {
	if amount <= 0 {
		return Handle[Object]{}, false
	}
	h, ok := w.Objects.Add(Object{Fields: [12]int32{3, amount, c.Map, c.X, c.Y, c.Floor, 10: now, 11: now >> 31}})
	if ok {
		w.trackGround(h, &groundAsset{})
	}
	return h, ok
}

func (w *World) DropAsset(p *Presence, l *character.Login, c Cell, slot int, pet bool, now, eat int32, edit func() bool) (Handle[Object], bool) {
	return w.dropAsset(p, l, c, slot, pet, now, eat, nil, edit)
}

func (w *World) dropAsset(p *Presence, l *character.Login, c Cell, slot int, pet bool, now, eat int32, mail *PetMailRequest, edit func() bool) (Handle[Object], bool) {
	var zero, h Handle[Object]
	if p == nil || l == nil || slot < 0 || !w.Objects.contains(c) || w.HouseSaving(c) {
		return zero, false
	}
	var view Appearance
	kind, number := int32(2), int32(-1)
	if pet {
		if slot >= 5 || l.Pets[slot] == nil || l.Pets[slot].Fields[56] != 0 {
			return zero, false
		}
		view.Pet, kind, h = l.Pets[slot], 1, p.FieldPets[slot]
		for _, id := range p.Pets {
			if v, ok := w.Pet(id); ok && v.Pet == view.Pet && !v.Bank && v.Slot == slot {
				number = int32(id.Number())
				break
			}
		}
	} else {
		if slot >= len(l.Items) || l.Items[slot] == nil {
			return zero, false
		}
		view.Item = l.Items[slot]
		for _, id := range p.Items {
			if v, ok := w.Item(id); ok && v.Item == view.Item && !v.Bank && v.Slot == slot && v.Pet == (Handle[OwnedPet]{}) {
				number = int32(id.Number())
				break
			}
		}
	}
	if number < 0 {
		return zero, false
	}
	existing := h != zero
	if existing {
		o, ok := w.Objects.Get(h)
		if !ok || o.Fields[0] != 1 || o.Fields[1] != number || w.Objects.Appearance(h).Pet != view.Pet || w.ground[h] != nil {
			return zero, false
		}
		c = o.Cell()
	} else {
		var ok bool
		h, ok = w.Objects.Add(Object{Fields: [12]int32{kind, number, c.Map, c.X, c.Y, c.Floor, 10: now, 11: now >> 31}})
		if !ok {
			return zero, false
		}
	}
	g := &groundAsset{eat: eat, mail: mail}
	owners := []assetOwner{{presence: p, login: l}, {presence: &g.presence, login: &g.login, ground: true}}
	if !w.editAssets(owners, func() bool {
		if pet {
			if mail != nil {
				mail.detach(l, view.Pet, g)
			}
			delete(l.Pets, slot)
			if l.State.DefaultPet == int32(slot) {
				l.State.DefaultPet = -1
			}
			f := &view.Pet.Fields
			if !existing {
				f[3], f[4], f[5], f[6], f[7] = c.Map, c.Floor, c.X, c.Y, (l.State.Dir+4)&7
			}
			f[70] = 0
			g.login.Pets = map[int]*character.Pet{0: view.Pet}
		} else {
			l.Items[slot] = nil
			g.login.Items = []*character.Item{view.Item}
		}
		return edit()
	}) {
		if !existing {
			w.Objects.Remove(h)
		}
		return zero, false
	}
	if existing {
		p.FieldPets[slot] = zero
		w.Objects.SetTime(h, now)
	}
	w.Objects.SetAppearance(h, view)
	w.trackGround(h, g)
	return h, true
}

func (w *World) PickAsset(p *Presence, l *character.Login, h Handle[Object], slot int, edit func() bool) (int32, bool) {
	g := w.ground[h]
	o, ok := w.Objects.Get(h)
	if !ok || !w.GroundActive(h) || w.HouseSaving(o.Cell()) || slot < 0 || p == nil || l == nil || o.Fields[2] != l.State.MapID || o.Fields[5] != l.State.Floor {
		return 0, false
	}
	owners := []assetOwner{{presence: p, login: l}, {presence: &g.presence, login: &g.login, ground: true}}
	if !w.editAssets(owners, func() bool {
		switch o.Fields[0] {
		case 1:
			pet := g.login.Pets[0]
			if slot >= 5 || pet == nil || l.Pets[slot] != nil || w.Objects.Appearance(h).Pet != pet || g.mail != nil {
				return false
			}
			if pet.Fields[56] != 0 && (pet.Fields[56] < 6 || pet.Text[3] != l.State.CDKey || pet.Fields[48] != l.State.Registration) {
				return false
			}
			if l.Pets == nil {
				l.Pets = make(map[int]*character.Pet)
			}
			l.Pets[slot] = pet
			pet.Fields[56], pet.Fields[58] = 0, 0
			delete(g.login.Pets, 0)
		case 2:
			if slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[slot] != nil || len(g.login.Items) != 1 || g.login.Items[0] != w.Objects.Appearance(h).Item {
				return false
			}
			l.Items[slot], g.login.Items[0] = g.login.Items[0], nil
		default:
			return false
		}
		return edit()
	}) {
		return 0, false
	}
	delete(w.ground, h)
	w.Objects.Remove(h)
	return g.eat, true
}

func (w *World) PlaceBox(c Cell, item *character.Item, now int32) (Handle[Object], bool) {
	if item == nil || !w.Objects.contains(c) || w.HouseSaving(c) {
		return Handle[Object]{}, false
	}
	id, ok := w.items.Acquire(OwnedItem{Item: item})
	if !ok {
		return Handle[Object]{}, false
	}
	h, ok := w.Objects.Add(Object{Fields: [12]int32{2, int32(id.Number()), c.Map, c.X, c.Y, c.Floor, 10: now, 11: now >> 31}})
	if !ok || !w.Objects.SetAppearance(h, Appearance{Item: item}) {
		if ok {
			w.Objects.Remove(h)
		}
		w.items.Release(id)
		return Handle[Object]{}, false
	}
	g := &groundAsset{}
	g.presence.Items = []Handle[OwnedItem]{id}
	g.login.Items = []*character.Item{item}
	w.trackGround(h, g)
	return h, true
}

func (w *World) OpenBox(h Handle[Object], box *character.Item, party map[*Presence]*character.Login, edit func() bool) bool {
	g := w.ground[h]
	if !w.GroundActive(h) || w.FrozenGround(h) || len(g.login.Items) != 1 || box == nil || g.login.Items[0] != box || w.Objects.Appearance(h).Item != box || len(party) < 1 || len(party) > 5 {
		return false
	}
	owners := []assetOwner{{presence: &g.presence, login: &g.login, ground: true}}
	for p, l := range party {
		owners = append(owners, assetOwner{presence: p, login: l})
	}
	if !w.editAssets(owners, func() bool {
		g.login.Items[0] = nil
		return edit()
	}) {
		return false
	}
	return w.ReleaseGround(h)
}

func (w *World) ReleaseGround(h Handle[Object]) bool {
	g := w.ground[h]
	if g == nil || w.FrozenGround(h) || !w.Objects.Remove(h) {
		return false
	}
	delete(w.ground, h)
	for _, item := range g.presence.Items {
		w.items.Release(item)
	}
	for _, pet := range g.presence.Pets {
		w.pets.Release(pet)
	}
	return true
}
