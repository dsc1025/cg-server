package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
)

type PetMailRequest struct {
	Sender, Recipient character.Key
	Index, Route      int32
	Attachment        int
}

func (m *PetMailRequest) detach(l *character.Login, pet *character.Pet, g *groundAsset) {
	if m.Attachment >= 0 {
		g.login.Items = []*character.Item{l.Items[m.Attachment]}
		l.Items[m.Attachment] = nil
	}
	a, f := &l.State, &pet.Fields
	pet.Text[3], pet.Text[4] = a.CDKey, a.Name
	f[40], f[48], f[56], f[57], f[58] = 5000, a.Registration, 2, m.Index, 0
	f[59], f[60], f[61], f[62] = a.MapID, 0, a.X, a.Y
	f[63], f[65] = m.Route, 0
}

func (w *World) DispatchPetMail(p *Presence, l *character.Login, slot int, now, eat int32, mail PetMailRequest, edit func() bool) (Handle[Object], bool) {
	var zero Handle[Object]
	if p == nil || l == nil || slot < 0 || slot >= 5 || mail.Index < 0 || uint32(mail.Route) > 3 || mail.Recipient.Account == "" || edit == nil {
		return zero, false
	}
	actor, ok := w.Player(p.Actor)
	pet := l.Pets[slot]
	if !ok || actor.Key != mail.Sender || pet == nil || pet.Fields[0] != 3 || pet.Fields[70] == 3 || p.FieldPets[slot] != zero ||
		!slices.ContainsFunc(pet.Skills[:], func(id int32) bool { return uint32(id-0x22c4) < 4 }) {
		return zero, false
	}
	if i := mail.Attachment; i != -1 && (i < 8 || i >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[i] == nil || l.Items[i].Fields[54] == 0) {
		return zero, false
	}
	if !w.Objects.data.Walkable(resource.Location{Floor: 888}, 3, 3) {
		return zero, false
	}
	for _, g := range w.ground {
		if g.mail != nil && g.mail.Index == mail.Index {
			return zero, false
		}
	}
	return w.dropAsset(p, l, Cell{Floor: 888, X: 3, Y: 3}, slot, true, now, eat, &mail, edit)
}

func (w *World) TransferMailAttachment(h Handle[Object], p *Presence, l *character.Login, slot int, returning bool, edit func() bool) bool {
	g := w.ground[h]
	if !w.GroundActive(h) || g.mail == nil || p == nil || l == nil || edit == nil || slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[slot] != nil {
		return false
	}
	pet := g.login.Pets[0]
	if pet == nil || pet.Fields[57] != g.mail.Index || len(g.login.Items) != 1 || g.login.Items[0] == nil {
		return false
	}
	key := g.mail.Recipient
	if returning {
		key = g.mail.Sender
	}
	actor, ok := w.Player(p.Actor)
	if !ok || actor.Key != key {
		return false
	}
	owners := []assetOwner{{presence: p, login: l}, {ground: true, presence: &g.presence, login: &g.login}}
	return w.editAssets(owners, func() bool {
		l.Items[slot], g.login.Items[0] = g.login.Items[0], nil
		if returning {
			pet.Fields[65] = 3
		}
		return edit()
	})
}

func (w *World) ReturnMailPet(h Handle[Object], p *Presence, l *character.Login, at Cell, now int32) bool {
	g := w.ground[h]
	if !w.GroundActive(h) || g.mail == nil || p == nil || l == nil || len(g.login.Items) > 0 && g.login.Items[0] != nil {
		return false
	}
	actor, ok := w.Player(p.Actor)
	pet := g.login.Pets[0]
	a := &l.State
	if !ok || actor.Key != g.mail.Sender || w.byKey[actor.Key] != p || pet == nil || pet.Fields[57] != g.mail.Index ||
		pet.Text[3] != a.CDKey || pet.Text[4] != a.Name || pet.Fields[48] != a.Registration || a.MapID != at.Map || a.Floor != at.Floor {
		return false
	}
	if !w.Objects.data.Walkable(resource.Location{Group: int(at.Map), Floor: uint32(at.Floor)}, int(at.X), int(at.Y)) || !w.Objects.Move(h, at) {
		return false
	}
	f := &pet.Fields
	f[3], f[4], f[5], f[6] = at.Map, at.Floor, at.X, at.Y
	f[40], f[56], f[57], f[58] = 5000, 6, -1, now
	g.mail = nil
	w.Objects.SetTime(h, now)
	w.trackGround(h, g)
	return true
}
