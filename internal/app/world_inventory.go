package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

type inventoryView struct {
	cfg   settings
	login *character.Login
	now   int32
}

func (v inventoryView) record(i *character.Item, pet *character.Pet, slot int) string {
	if i == nil {
		return fmt.Sprintf("%d|||||||||||||", slot)
	}
	i.StartTimer(v.cfg.data.Crafting, v.now)
	f := &i.Fields
	key := v.login.State.CDKey
	if pet != nil {
		key = pet.Text[2]
	}
	flags := i.DisplayFlags(key, i.Usable(v.login, pet, v.cfg.data.Skills))
	name, memo := i.Text[0], i.Text[2]
	kind := 0
	switch {
	case memo != "" && f[4]&1 != 0:
		kind = 5
	case memo != "" && f[4]&2 != 0:
		kind = 1
	case f[64] != 0:
		kind = 4
	}
	if f[3] == 47 {
		memo = ""
	}
	var effects string
	if f[63] != 0 {
		name = i.Text[1]
		effects = v.effects(i, pet == nil)
	}
	bits := f[7]
	if i.Category() == 2 {
		if f[5] == 1 {
			bits |= 8
		} else {
			bits |= 4
		}
	}
	quantity := f[9]
	if f[10] == 1 {
		quantity = 0
	}
	return shortField(fmt.Sprintf("%d|%s|%d|%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s", slot, prepared(name, 1023), kind, prepared(effects, 2047), i.DisplayImage(), bits, f[6], f[8], f[11], flags, f[0], f[3], quantity, prepared(memo, 1023)), 511)
}
func (v inventoryView) petRecord(p *character.Pet, slot int) (string, error) {
	if p == nil || slot < 0 || slot >= 5 {
		return "", protocol.ErrFrame
	}
	return v.record(p.Equipment[slot], p, slot), nil
}
func (v inventoryView) inventory() (string, error) {
	var b strings.Builder
	limit := min(len(v.login.Items), int(v.login.State.ItemLimit), 28+int(max(0, min(4, v.cfg.primary.Integer("extbagpage", 0))))*20)
	if limit < 0 {
		return "", protocol.ErrFrame
	}
	for slot, i := range v.login.Items[:limit] {
		if i == nil {
			continue
		}
		if slot > 27 {
			slot = 8 + (slot-8)%20
			i = v.login.Items[slot]
		}
		b.WriteString(v.record(i, nil, slot))
		b.WriteByte('|')
		if b.Len() > 16382 {
			return "", protocol.ErrFrame
		}
	}
	if b.Len() == 0 {
		return "", nil
	}
	return textPacket("rU", strings.TrimSuffix(b.String(), "|")), nil
}
