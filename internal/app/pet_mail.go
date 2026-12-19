package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"slices"
	"strings"
	"time"
)

type petDelivery struct {
	origin    game.Cell
	delivered bool
	game.PetMailRequest
	object                 game.Handle[game.Object]
	target, text           string
	flags, guild, sequence int32
	last                   time.Time
	steps                  int
}

func (s *server) receivePetMail(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.trade.phase != 0 || v.stallID != 0 {
		return handled, nil
	}
	num := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	to, slot, item, flags := num(1), int(num(2)), int(num(3)), num(5)
	if q.fields[0] == "PfqV" {
		flags |= 256
	}
	var c storage.Contact
	if flags&256 != 0 {
		target := s.profileTarget(v, 1, to)
		if target == nil {
			return handled, nil
		}
		c = makeContact(target, 0)
	} else {
		if uint32(to) >= 60 {
			return handled, nil
		}
		c = v.bundle.AddressBook()[to]
	}
	l := &v.login
	pet := l.Pets[slot]
	if c.Key.Account == "" || slot < 0 || slot >= 5 || pet == nil || pet.Fields[56] != 0 || pet.Fields[70] == 3 || !slices.ContainsFunc(pet.Skills[:], func(id int32) bool { return uint32(id-0x22c4) < 4 }) {
		return handled, nil
	}
	if item != -1 {
		if item < 8 || item >= 28 || v.inventoryPage < 0 {
			return handled, nil
		}
		item += v.inventoryPage * 20
		if item >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[item] == nil || l.Items[item].Fields[54] == 0 {
			return handled, nil
		}
	}
	limit := s.cfg.setup.Numbers["petnum"]
	if limit <= 0 || len(s.petMail) >= int(limit) {
		return handled, nil
	}
	index := s.petMailCursor
	used := make(map[int32]bool, len(s.petMail))
	for _, m := range s.petMail {
		used[m.Index] = true
	}
	for range limit {
		index = (index + 1) % limit
		if !used[index] {
			break
		}
	}
	route := game.PetMailRoute(pet, int(s.cfg.primary.Integer("petdropbpmax", 200)), s.itemRoll(0, 99))
	req := game.PetMailRequest{Sender: v.lock.Key, Recipient: c.Key, Index: index, Route: route, Attachment: item}
	now := int32(q.now.Unix())
	battle := l.State.DefaultPet == int32(slot)
	h, ok := s.world.DispatchPetMail(v.presence, l, slot, now, v.petEat[slot], req, func() bool { return true })
	if !ok {
		return handled, nil
	}
	s.petMailCursor = index
	s.petMail = append(s.petMail, petDelivery{PetMailRequest: req, object: h, target: c.Name, text: loginText(protocol.Unescape(protocol.Field(q.fields, 4)), 511), flags: flags, guild: l.State.GuildID, sequence: l.State.Sequence, last: q.now, origin: cell(p)})
	at, _, _ := s.dropCell(p, v, 0, true)
	s.mailEffect(h, pet, at, l.State.Dir, 0)
	v.petEat[slot] = 0
	out := ""
	if battle {
		out = s.dismount(p, v)
	}
	if v.displaySlot == slot {
		v.displaySlot = -1
		if record, err := s.playerRecord(v); err == nil {
			s.nearbyPacket(p.recipient, nil, textPacket("nsY", record))
		}
	}
	view := inventoryView{s.cfg, l, now}
	if item >= 0 {
		out += view.slots(v.inventoryPage, item)
	}
	clear, _ := s.petSlotPackets(view, slot, false)
	return handled, []byte(out + clear + s.mailNotice(1304, c.Name))
}

func (s *server) mailEffect(h game.Handle[game.Object], pet *character.Pet, c game.Cell, dir, arriving int32) {
	record, err := s.objectRecord(h)
	if err != nil {
		return
	}
	packet := strings.TrimSuffix(Numbers("lDuJ", int32(h.Number()), pet.Fields[1], c.X, c.Y, dir, arriving, pet.Fields[63]), "\n") + protocol.Escape(record) + " \n"
	var src game.Recipient
	src.Scene.Map, src.Scene.Floor, src.Scene.Generation = c.Map, c.Floor, uint64(uint32(s.cfg.data.FindMap(point(c).Location).Sequence))
	src.X, src.Y = c.X, c.Y
	s.viewers(src, false, func(q *link, t *player) {
		if !t.walk.battle && t.login.State.OtherFlags&0x40 == 0 {
			s.sendSelection(q, []byte(packet))
		}
	})
}

func mailPetName(pet *character.Pet) string {
	if pet.Text[1] != "" {
		return pet.Text[1]
	}
	return pet.Text[0]
}

func (s *server) giveMailItem(m *petDelivery, p *link, v *player, returning bool, now int32) bool {
	l := &v.login
	for i := 8; i < min(len(l.Items), int(l.State.ItemLimit)); i++ {
		if l.Items[i] != nil {
			continue
		}
		if !s.world.TransferMailAttachment(m.object, v.presence, l, i, returning, func() bool { return true }) {
			return false
		}
		s.sendSelection(p, []byte((inventoryView{s.cfg, l, now}).slots(v.inventoryPage, i)))
		return true
	}
	return false
}

func (s *server) deliverPetMail(m *petDelivery, pet *character.Pet, p *link, v *player, at time.Time) {
	index := mailSenderIndex(v, m.Sender)
	op, flags := "Mhbt", m.flags
	if flags&256 != 0 {
		index = -1
		if m.guild > 0 && m.guild == v.login.State.GuildID {
			index = m.sequence
		}
		op, flags = "Rll", flags&255
	}
	name := mailPetName(pet)
	if index < 0 {
		s.sendSelection(p, []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[1301], pet.Text[4], name))))
		return
	}
	image := int32(-1)
	notice := ""
	if item := s.world.MailAttachment(m.object); item != nil {
		image = item.Fields[1]
		skill := slices.IndexFunc(pet.Skills[:], func(id int32) bool { return uint32(id-0x22c4) < 4 })
		valid := false
		if skill >= 0 && s.cfg.data.Skills != nil {
			_, valid = s.cfg.data.Skills.TechIndex[pet.Skills[skill]]
		}
		if valid && !s.giveMailItem(m, p, v, false, int32(at.Unix())) {
			notice = s.mailNotice(1307, item.Text[0])
		} else {
			notice = textPacket("Zd", fmt.Sprintf(s.cfg.messages[1305], pet.Text[4], item.Text[0]))
		}
	}
	at = at.Local()
	payload := fmt.Sprintf("%4d/%2d/%02d %2d:%02d|%s|%d|%d|%s|%d", at.Year(), at.Month(), at.Day(), at.Hour(), at.Minute(), m.text, pet.Fields[1], pet.Fields[8], prepared(name, 127), image)
	s.sendSelection(p, []byte(mailPacket(op, index, payload, flags)+notice))
	pet.Fields[64]++
	m.delivered = true
	m.text = ""
}
