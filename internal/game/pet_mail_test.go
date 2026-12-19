package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestMailAssetOwnership(t *testing.T) {
	d := worldData()
	d.Maps[resource.Location{Floor: 888}] = &resource.Map{Width: 4, Height: 4, Extension: []byte{1}}
	d.Maps[resource.Location{Floor: 1}].SetWalkable(1, 1, 1)
	w, err := NewWorld(d, Capacity{Connections: 2, Items: 3, Pets: 1, Objects: 3, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	mail := PetMailRequest{Sender: character.Key{Account: "a", Registration: 1}, Recipient: character.Key{Account: "a", Registration: 2}, Attachment: 8}
	newLogin := func(k character.Key) *character.Login {
		return &character.Login{State: character.State{WhichType: 1, CDKey: string(k.Account), Name: "owner", Registration: k.Registration, Floor: 1, ItemLimit: 9}, Items: make([]*character.Item, 9)}
	}
	l, other := newLogin(mail.Sender), newLogin(mail.Recipient)
	item := &character.Item{Fields: [79]int32{54: 1}}
	pet := &character.Pet{Skills: [10]int32{0x22c4}, Fields: [73]int32{0: 3, 70: 2}, Equipment: [5]*character.Item{{}}}
	l.Items[8], l.Pets = item, map[int]*character.Pet{0: pet}
	p, ok := w.Enter(session.ID{Serial: 1}, mail.Sender, l)
	if !ok {
		t.Fatal("sender")
	}
	q, ok := w.Enter(session.ID{Serial: 1, Slot: 1}, mail.Recipient, other)
	if !ok {
		t.Fatal("recipient")
	}
	petID, itemID := p.Pets[0], p.Items[0]
	reject := func() bool { return false }
	accept := func() bool { return true }
	if _, ok := w.DispatchPetMail(p, l, 0, 5, 20, mail, reject); ok || l.Pets[0] != pet || l.Items[8] != item || pet.Fields[56] != 0 || len(w.GroundObjects()) != 0 {
		t.Fatal("dispatch rollback")
	}
	h, ok := w.DispatchPetMail(p, l, 0, 5, 20, mail, accept)
	if !ok || l.Pets[0] != nil || l.Items[8] != nil || len(p.Pets)+len(p.Items) != 0 || pet.Fields[56] != 2 || l.State.DefaultPet != -1 {
		t.Fatal("dispatch")
	}
	at := Cell{Floor: 1, X: 1, Y: 1}
	if w.ReturnMailPet(h, p, l, at, 10) || w.TransferMailAttachment(h, p, l, 8, false, accept) || w.TransferMailAttachment(h, q, other, 8, false, reject) {
		t.Fatal("unresolved attachment")
	}
	if other.Items[8] != nil || !w.TransferMailAttachment(h, q, other, 8, false, accept) || other.Items[8] != item || q.Items[0] != itemID || w.TransferMailAttachment(h, p, l, 8, true, accept) {
		t.Fatal("attachment ownership")
	}
	if w.ReturnMailPet(h, q, other, at, 10) || !w.ReturnMailPet(h, p, l, at, 10) {
		t.Fatal("sender identity")
	}
	if _, ok := w.PickAsset(q, other, h, 0, accept); ok {
		t.Fatal("wrong registration")
	}
	eat, ok := w.PickAsset(p, l, h, 0, accept)
	if !ok || eat != 20 || l.Pets[0] != pet || pet.Fields[56] != 0 || p.Pets[0] != petID || len(p.Items) != 1 || len(w.GroundObjects()) != 0 {
		t.Fatal("returned pet and equipment")
	}
}
