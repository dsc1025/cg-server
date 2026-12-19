package config

import (
	"testing"
	"time"
)

func TestRuntimeLimits(t *testing.T) {
	s := Setup{Numbers: map[string]int32{"dbquenum": 1, "authquenum": 2}}
	p := Primary{"sleepms": "101", "maxskilllevel": "31", "maxrebirthlevel": "-1"}
	r, e := p.Runtime(s)
	if e != nil || r.Idle != 100*time.Millisecond || r.SkillLevels != 30 || r.RebirthLevels != 6 || r.LoginLimit != 5 {
		t.Fatal(e, r)
	}
	for value, want := range map[string]time.Duration{"-1": 0, "0": 0, "25": 25 * time.Millisecond} {
		r, err := (Primary{"sleepms": value}).Runtime(s)
		if err != nil || r.Idle != want {
			t.Fatal(value, r.Idle, err)
		}
	}
	for _, key := range []string{"npccreatenum", "housenum", "techareamemorynum"} {
		s.Numbers[key] = -1
		if _, e := p.Runtime(s); e == nil {
			t.Fatal(key)
		}
		delete(s.Numbers, key)
	}
}
