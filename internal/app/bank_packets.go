package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
	"strings"
)

func bankPacket(object int32, payload string) string {
	return strings.TrimSuffix(Numbers("BZ", 23, 0, 339, object), "\n") + protocol.Escape(payload) + " \n"
}

func bankItemRecord(item *character.Item) string {
	if item == nil {
		return "|||||||"
	}
	f := &item.Fields
	name := item.Text[1]
	if f[63] == 0 {
		name = item.Text[0]
	}
	copyItem := *item
	if f[63] != 1 {
		copyItem.Fields[63] = 0
	}
	image := ""
	if n := copyItem.DisplayImage(); n != -1 {
		image = strconv.Itoa(int(n))
	}
	quantity := f[9]
	if f[10] < 2 {
		quantity = 0
	}
	flags, kind := 0, 0
	if f[4]&1 != 0 {
		flags = 256
	} else if f[4]&2 != 0 {
		flags = 512
	}
	switch {
	case item.Text[2] != "" && flags == 256:
		kind = 5
	case item.Text[2] != "" && flags == 512:
		kind = 1
	case f[64] != 0:
		kind = 4
	}
	return fmt.Sprintf("%s|%d|%d|%s|%s|%d|", image, quantity, flags, name, item.Text[2], kind)
}

func tradePetRecord(pet *character.Pet, name string) string {
	f, v := &pet.Fields, &pet.Status
	var b strings.Builder
	b.WriteString(name + "|")
	decimalFields(&b, f[8], f[17], v.Values[0], v.Values[1])
	for _, value := range f[11:16] {
		decimalFields(&b, value/100)
	}
	decimalFields(&b, pet.Loyalty, f[52])
	b.WriteString(pet.Text[0] + "|")
	decimalFields(&b, f[2])
	decimalFields(&b, v.Values[2:]...)
	decimalFields(&b, v.Elements[:]...)
	return b.String()
}

func bankPetRecord(pet *character.Pet, skills *resource.Skills, batch, page bool) string {
	if pet == nil {
		if batch {
			return strings.Repeat("|", 28)
		}
		return strings.Repeat("|", 35)
	}
	f, v := &pet.Fields, &pet.Status
	name := pet.Text[1]
	if name == "" {
		name = pet.Text[0]
	}
	var b strings.Builder
	if batch {
		decimalFields(&b, f[2], f[8], f[17], f[9], v.Values[0], f[10], v.Values[1])
		decimalFields(&b, v.Values[2:]...)
		decimalFields(&b, f[18:22]...)
		decimalFields(&b, f[52])
		b.WriteString(name + "|")
	} else {
		b.WriteString(tradePetRecord(pet, name))
		if page {
			decimalFields(&b, 1, 2)
		} else {
			decimalFields(&b, pet.Weight, pet.Capacity)
		}
	}
	for _, id := range pet.Skills {
		if i, ok := skills.TechIndex[id]; ok {
			b.WriteString(skills.Techs[i].Text[0])
		}
		b.WriteByte('|')
	}
	return b.String()
}

func (s *server) bankPagePacket(v *player, batch bool) string {
	l, page := &v.login, v.bankPage
	var b strings.Builder
	if !batch {
		b.WriteString("A|")
	}
	for i := range 20 {
		b.WriteString(bankItemRecord(l.Bank[page*20+i]))
	}
	for i := range 5 {
		b.WriteString(bankPetRecord(l.BankPets[page*5+i], s.cfg.data.Skills, batch, true))
	}
	b.WriteString(strconv.Itoa(int(l.State.PoolGold)))
	return bankPacket(int32(v.presence.Object.Number()), b.String())
}
