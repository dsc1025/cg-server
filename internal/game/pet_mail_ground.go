package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func PetMailRoute(p *character.Pet, maximum, roll int) int32 {
	if p == nil || roll < 0 || roll >= 100 {
		return -1
	}
	var total int32
	for i, n := range p.Bonus {
		if maximum < 64 {
			n = int32(uint32(p.Fields[45]) >> (6 * i) & 63)
		}
		total += n
	}
	thresholds := [3]int{10, 30, 60}
	switch {
	case total < 91:
		thresholds = [3]int{40, 70, 90}
	case total < 95:
		thresholds = [3]int{35, 65, 85}
	case total < 100:
		thresholds = [3]int{25, 50, 75}
	case total < 105:
		thresholds = [3]int{15, 35, 65}
	}
	for i, n := range thresholds {
		if roll < n {
			return int32(i)
		}
	}
	return 3
}

func (w *World) MailAttachment(h Handle[Object]) *character.Item {
	g := w.ground[h]
	if g == nil || g.mail == nil || len(g.login.Items) != 1 {
		return nil
	}
	return g.login.Items[0]
}

func (w *World) ResetMailRoute(h Handle[Object], m *PetMailRequest, mode, now int32) bool {
	g := w.ground[h]
	if g == nil || m == nil || mode < 4 || mode > 6 {
		return false
	}
	pet := g.login.Pets[0]
	if pet == nil || w.Objects.Appearance(h).Pet != pet || pet.Fields[56] == 0 {
		return false
	}
	if g.mail != nil && (g.mail.Index != m.Index || g.mail.Sender != m.Sender || pet.Fields[57] != m.Index) {
		return false
	}
	m.Index, m.Recipient = -1, character.Key{}
	if mode == 6 && w.MailAttachment(h) == nil {
		g.mail = nil
	} else {
		copy := *m
		g.mail = &copy
	}
	f := &pet.Fields
	f[57], f[56], f[40], f[58] = -1, mode, 5000, now
	if mode == 4 {
		f[40] = 500
	}
	return true
}

func (w *World) MoveMailPet(h Handle[Object], c Cell, mode, now int32) bool {
	g := w.ground[h]
	if g == nil || mode < 2 || mode > 7 || g.login.Pets[0] == nil {
		return false
	}
	pet := g.login.Pets[0]
	if pet.Fields[56] == 0 || g.mail == nil && mode < 6 || mode >= 6 && w.MailAttachment(h) != nil {
		return false
	}
	if !w.Objects.data.Walkable(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)}, int(c.X), int(c.Y)) || !w.Objects.Move(h, c) {
		return false
	}
	f := &pet.Fields
	f[3], f[4], f[5], f[6] = c.Map, c.Floor, c.X, c.Y
	if f[56] != mode {
		f[58] = now
	}
	f[56], f[40] = mode, 5000
	switch mode {
	case 4:
		f[40] = 500
	case 7:
		f[40] = 3000
	}
	if mode >= 6 {
		g.mail = nil
		f[57] = -1
	}
	w.Objects.SetTime(h, now)
	w.trackGround(h, g)
	return true
}

func (w *World) DropMailAttachment(h Handle[Object], at *Cell, now int32) (Handle[Object], bool) {
	var zero Handle[Object]
	item := w.MailAttachment(h)
	if item == nil {
		return zero, false
	}
	g := w.ground[h]
	owners := []assetOwner{{ground: true, presence: &g.presence, login: &g.login}}
	if at == nil || item.Fields[53] == 1 {
		return zero, w.editAssets(owners, func() bool { g.login.Items[0] = nil; g.login.Pets[0].Fields[65] = 1; return true })
	}
	c := *at
	if !w.Objects.data.Walkable(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)}, int(c.X), int(c.Y)) {
		return zero, false
	}
	for _, id := range g.presence.Items {
		owned, ok := w.Item(id)
		if !ok || owned.Item != item {
			continue
		}
		obj, ok := w.Objects.Add(Object{Fields: [12]int32{2, int32(id.Number()), c.Map, c.X, c.Y, c.Floor, 10: now, 11: now >> 31}})
		if !ok {
			return zero, false
		}
		drop := &groundAsset{}
		owners = append(owners, assetOwner{ground: true, presence: &drop.presence, login: &drop.login})
		if !w.editAssets(owners, func() bool {
			drop.login.Items = []*character.Item{item}
			g.login.Items[0] = nil
			g.login.Pets[0].Fields[65] = 2
			return true
		}) {
			w.Objects.Remove(obj)
			return zero, false
		}
		w.Objects.SetAppearance(obj, Appearance{Item: item})
		w.trackGround(obj, drop)
		return obj, true
	}
	return zero, false
}
