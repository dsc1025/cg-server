package app

import "github.com/dsc1025/cg-server/internal/resource"

func (s settings) sources() resource.Sources {
	return resource.Sources{ProfileVersion: s.setup.Numbers["profileversion"], AboutVersion: s.setup.Numbers["aboutversion"], RebirthLevels: int(s.runtime.RebirthLevels), Slots: uint16(s.setup.Numbers["fdnum"]), HouseCapacity: int(s.setup.Numbers["housenum"]), SkillLevels: int(s.runtime.SkillLevels), DungeonLimit: s.setup.Numbers["autodungeonnum"], Path: func(k string) string {
		if p, ok := s.runtime.Paths[k]; ok {
			return p
		}
		return s.setup.Resource(k)
	}, Enabled: func(k string) bool { return s.primary.Integer(k, 0) == 1 }}
}
