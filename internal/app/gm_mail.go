package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
)

func (c *gmCall) directMessage() string {
	s := c.s
	if c.name == "telcdkey" {
		account, msg, ok := strings.Cut(c.args, " ")
		if !ok || account == "" || msg == "" {
			return c.fail("usage: [telcdkey account message]")
		}
		p, _ := c.find(account, false, false)
		if p == nil {
			return c.fail("telcdkey Not Found")
		}
		s.sendSelection(p, []byte(textPacket("Zd", msg)))
		if p.entry.Closing {
			return c.fail("message delivery failed")
		}
		return textPacket("Zd", "telcdkey Ok")
	}
	args := strings.Fields(c.args)
	const usage = "usage: [systemmail account registration message]"
	if len(args) != 3 || len(args[0]) >= 32 || len(args[2]) >= 512 {
		return c.fail(usage)
	}
	reg, ok := gmNumber(args[1])
	if !ok {
		return c.fail(usage)
	}
	key := character.Key{Account: character.AccountID(args[0]), Registration: reg}
	c.target = fmt.Sprintf("account=%s registration=%d", key.Account, reg)
	mail := pendingMail{payload: systemMail(args[2])}
	if p, v := s.onlineCharacter(key); v != nil {
		if !s.deliverMail(p, v, mail) {
			return c.fail("local mail delivery incomplete")
		}
	} else if !s.queueMail(key, mail) {
		return c.fail("mail forwarding failed")
	}
	return textPacket("Zd", "GM command completed.")
}

type facingMailTarget struct {
	pet    *character.Pet
	state  *character.State
	mail   *petDelivery
	number int
}

func (c *gmCall) facingMail(name string, ordinal int) facingMailTarget {
	s := c.s
	var last facingMailTarget
	for _, h := range s.world.Objects.At(frontCell(c.p, c.v)) {
		obj, ok := s.world.Objects.Get(h)
		if !ok || obj.Fields[0] != 1 {
			continue
		}
		look := s.world.Objects.Appearance(h)
		t := facingMailTarget{pet: look.Pet, state: look.NPC, number: int(obj.Fields[1])}
		var display string
		if t.pet != nil {
			display = mailPetName(t.pet)
			for i := range s.petMail {
				if s.petMail[i].object == h {
					t.mail = &s.petMail[i]
					break
				}
			}
		} else {
			if t.state == nil {
				for _, slot := range s.slots {
					if v := s.observer(s.links[slot]); v != nil && v.presence.Object == h {
						t.state = &v.login.State
						break
					}
				}
			}
			if t.state == nil {
				continue
			}
			display = t.state.Name
		}
		if name != "" {
			if display == name {
				return t
			}
			continue
		}
		last = t
		ordinal--
		if ordinal == 0 {
			return t
		}
	}
	return last
}

func (c *gmCall) petMailInfo() string {
	var n int
	fmt.Sscan(c.args, &n)
	n = max(1, min(10, n))
	t := c.facingMail("", n)
	var f [73]int32
	var names [5]string
	kind := "pet"
	if t.pet != nil {
		f, names = t.pet.Fields, t.pet.Text
	} else if t.state != nil {
		kind = "character"
		names[0], names[1], names[2] = t.state.Name, t.state.OwnTitle, t.state.CDKey
		for i := 48; i <= 63; i++ {
			f[i], _ = fieldNumber(storage.PlayerInteger(t.state, i))
		}
	} else {
		c.result = "no character at selected position"
		return ""
	}
	c.target = fmt.Sprintf("%s=%d ordinal=%d mode=%d", kind, t.number, n, f[56])
	var out strings.Builder
	row := func(format string, a ...any) { out.WriteString(gmChat(fmt.Sprintf(format, a...), 4)) }
	row("Name:%s UserPetName:%s CdKey:%s", names[0], names[1], names[2])
	row("OwnerCdKey:%s OwnerCharName:%s", names[3], names[4])
	row("RegistNum:%d PetTime:%d MailMode:%d MailIndex:%d IdleTime:%d", f[48], f[55], f[56], f[57], f[58])
	row("MapId:%d FloorId:%d X:%d Y:%d PetMailEffect=%d", f[59], f[60], f[61], f[62], f[63])
	if m := t.mail; m != nil {
		if f[57] >= 0 && m.Index == f[57] {
			row("scd:%s sna:%s sre:%d ", m.Recipient.Account, m.target, m.Recipient.Registration)
			row("pcd:%s pna:%s pre:%d IdleTime=%d", m.Sender.Account, names[4], m.Sender.Registration, mailDelay(f[63]))
		}
		row("Sec:%d MSec:%d LoopInterval=%d", uint32(m.last.Unix()), m.last.Nanosecond()/1000, f[40])
	}
	return out.String()
}

func (c *gmCall) mailMode() string {
	s := c.s
	name, raw, _ := strings.Cut(c.args, " ")
	if name == "" {
		c.result = "usage: [setmailmode pet-name 4|5|6|100|200]"
		return s.mailNotice(1776, "")
	}
	var mode int32
	fmt.Sscan(raw, &mode)
	t := c.facingMail(name, 0)
	if t.pet == nil {
		if t.state != nil {
			c.result = "target is not a pet"
			return s.mailNotice(1791, name)
		}
		c.result = "named pet not in front"
		return s.mailNotice(1776, name)
	}
	f, m := &t.pet.Fields, t.mail
	if f[56] == 0 {
		c.result = "pet is not delivering mail"
		return s.mailNotice(1792, name)
	}
	if m == nil {
		return c.fail("pet mail processing unavailable")
	}
	c.target = fmt.Sprintf("pet_object=%d mail_mode=%d", m.object.Number(), f[56])
	switch mode {
	case 100:
		f[40], m.last = 5000, c.q.now
		c.target += " mail_watch=1"
		return s.mailNotice(1793, name)
	case 200:
		s.stepMail(m, t.pet, c.q.now)
		return ""
	case 4, 5, 6:
		c.target += fmt.Sprintf("->%d", mode)
		if !s.world.ResetMailRoute(m.object, &m.PetMailRequest, mode, int32(c.q.now.Unix())) {
			return c.fail("pet mail processing unavailable")
		}
		m.text, m.target = "", ""
	default:
		c.result = "unsupported mail mode"
	}
	return textPacket("Zd", fmt.Sprintf(s.cfg.messages[1794], name, mode))
}
