package config

import (
	"fmt"
	"path/filepath"
	"strings"
	"time"
)

type Runtime struct {
	Rules                                  Rules
	Idle                                   time.Duration
	LoginLimit, SkillLevels, RebirthLevels int32
	Paths                                  map[string]string
}

func (p Primary) Runtime(s Setup) (Runtime, error) {
	for _, key := range []string{"dbquenum", "authquenum"} {
		if s.Numbers[key] <= 0 {
			return Runtime{}, fmt.Errorf("invalid queue capacity: %s", key)
		}
	}
	for _, key := range []string{"npccreatenum", "techareamemorynum", "housenum"} {
		if s.Numbers[key] < 0 {
			return Runtime{}, fmt.Errorf("negative capacity: %s", key)
		}
	}
	level := func(key string, fallback int32) int32 {
		n := p.Integer(key, fallback)
		if n < 0 {
			return fallback
		}
		return min(n, 30)
	}
	paths := p.Paths()
	for k, v := range paths {
		paths[k] = filepath.FromSlash(strings.ReplaceAll(v, "\\", "/"))
	}
	return Runtime{
		Rules:         p.Rules(s),
		Idle:          time.Duration(max(0, min(100, p.Integer("sleepms", 10)))) * time.Millisecond,
		LoginLimit:    p.Integer("loginnum", 5),
		SkillLevels:   level("maxskilllevel", 10),
		RebirthLevels: level("maxrebirthlevel", 6),
		Paths:         paths,
	}, nil
}
