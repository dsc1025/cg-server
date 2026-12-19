package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) bindBattlePets(h battleHandle, b *game.BattleRuntime, n *game.BattleNotices) {
	s.world.BindCapture(n)
	maximum := max(1, int(s.cfg.primary.Integer("maxlevel", 130)))
	n.CapturePet = func(owner int, d *game.BattleActor) int {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return -1
		}
		slot := s.world.CapturePet(b, v.presence, &v.login, s.petFactory, d)
		if slot >= 0 {
			v.petEat[slot] = 0
			if status, err := petStatus(&v.login, slot, s.cfg.data, maximum); err == nil {
				s.sendSelection(p, []byte(status))
			}
		}
		return slot
	}
	n.CaptureRefresh = func(owner, slot int) bool {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil || v.login.RecalculatePet(slot, s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		v.login.Pets[slot].Fields[51] = 0
		for i := 0; i < 5; i++ {
			if v.login.Pets[i] == nil {
				n.PetChanged(owner, i, -1)
				continue
			}
			status, err := petSummary(&v.login, i, s.cfg.data, maximum)
			if err != nil {
				return false
			}
			skills, err := petSkills(&v.login, i, s.cfg.data, s.itemRoll)
			if err != nil {
				return false
			}
			s.sendSelection(p, []byte(status+skills))
		}
		return true
	}
	n.PetEnter = func(owner, side, slot int) bool {
		_, v := s.battlePlayer(h, b.Entry(owner))
		return v != nil && slot >= 0 && slot < 5 && s.enterSelectedPet(b, v, side, slot)
	}
	n.PetLeave = func(owner, slot, number int) bool {
		_, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil || slot < 0 || slot >= 5 || int(v.login.State.DefaultPet) != slot {
			return false
		}
		for _, id := range v.presence.Pets {
			pet, ok := s.world.Pet(id)
			if !ok || id.Number() != number || pet.Owner != v.presence.Actor || pet.Bank || pet.Slot != slot || pet.Pet != v.login.Pets[slot] {
				continue
			}
			if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
				delete(l.Pets, slot)
				l.State.DefaultPet = -1
				return true
			}) {
				return false
			}
			s.recallPet(v, slot)
			v.petEat[slot] = 0
			return true
		}
		return false
	}
	n.PetChanged = func(owner, slot int, mask int32) {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return
		}
		op := "IsSy " + protocol.Number(int32(slot))
		out := textPacket(op, "0")
		if pet := v.login.Pets[slot]; pet != nil {
			f := &pet.Fields
			switch mask {
			case 0x1000000:
				out = maskedNumbers(op, mask, f[70])
			case 0x3000000:
				out = maskedNumbers(op, mask, f[70], f[38])
			case 0x3000078:
				out = maskedNumbers(op, mask, f[9], pet.Status.Values[0], f[10], pet.Status.Values[1], f[70], f[38])
			}
		}
		s.sendSelection(p, []byte(out))
	}
}
