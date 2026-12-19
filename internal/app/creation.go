package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

func (s *server) prepareCreation(account character.AccountID, c character.Creation, now uint32, r resource.Random) (storage.Bundle, error) {
	if err := c.Validate(); err != nil {
		return storage.Bundle{}, err
	}
	d := s.cfg.data
	if d == nil || d.Items == nil || r == nil {
		return storage.Bundle{}, character.ErrCreation
	}
	i, ok := d.Items.Index[9200]
	if !ok || i < 0 || i >= len(d.Items.Templates) {
		return storage.Bundle{}, character.ErrCreation
	}
	t := d.Items.Templates[i]
	if t.Text[5] != "" {
		return storage.Bundle{}, character.ErrCreation
	}
	f, ok := t.Roll(r)
	if !ok {
		return storage.Bundle{}, character.ErrCreation
	}
	if roll := r(1, 100); roll < 1 || roll > 100 {
		return storage.Bundle{}, character.ErrCreation
	}
	f[67] = int32(now)
	if d.Crafting != nil && d.Crafting.Minutes(9200) > 0 {
		f[68] = 2
	} else {
		f[68], f[69] = 0, 0
	}
	if f[10] < 1 {
		f[9], f[10] = 1, 1
	} else {
		f[9] = min(f[9], f[10])
	}
	f[65] = f[13]
	v := s.cfg.primary.Integer
	options := character.CreationOptions{ItemLimit: v("defaultbagsize", 28), WalkInterval: s.cfg.setup.Numbers["walkinterval"], Power: v("initsta", 50), Dex: v("initdex", 50), Intelligence: v("initint", 50), Charm: v("initcharm", 60), Fame: v("initfame", 1000), Debugger: s.registration.isDebugger(string(account))}
	state, item, err := c.Initial(account, options, character.Crystal{Fields: f, Text: t.Text}, now)
	if err != nil {
		return storage.Bundle{}, err
	}
	return storage.InitialBundle(state, item)
}
func chooseLoginPoint(state *character.State, points resource.LoginPoints, r resource.Random) bool {
	if state.WhichType != 1 {
		return false
	}
	p, ok := points.Select(state.EndEvents[0]&1 != 0, state.LoginPoint, state.LoginCount >= 1, r)
	if !ok {
		return false
	}
	state.MapID, state.Floor, state.X, state.Y = p[0], p[1], p[2], p[3]
	return true
}
