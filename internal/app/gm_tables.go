package app

import (
	"fmt"
	"strings"
)

var gmTables = map[string]struct{ key, failure, success string }{
	"resettecharea":  {"techareafile", "tech area reload failed", "reset techarea OK"},
	"resetmsg":       {"msgtxtfile", "message reload failed", "reset msg OK"},
	"resetbadmsg":    {"badmsgtxtfile", "bad message reload failed", "reset badmsg OK"},
	"resetsuit":      {"suitfile", "suit reload failed", ""},
	"resetheadcover": {"headcoverlistfile", "head cover reload failed", ""},
	"resetexp":       {"explistfile", "experience table reload failed", ""},
	"resetenemyexp":  {"enemyexplistfile", "experience table reload failed", ""},
	"resetpartyexp":  {"partyexplistfile", "experience table reload failed", ""},
	"resetenemyai":   {"enemyaifile", "enemy AI reload failed", "reset EnemyAi OK"},
	"resetrss":       {"rssfile", "rss reload failed", "reset rss OK"},
	"resetgenebox":   {"geneboxratefile", "box rate reload failed", "resetgenebox OK"},
}

func (c *gmCall) reloadTable() string {
	spec := gmTables[c.name]
	s := c.s
	if c.name == "resetmsg" || c.name == "resettecharea" {
		for _, build := range s.dungeonBuilds {
			if build != nil {
				return c.fail("dungeon generation busy")
			}
		}
	}
	d := s.cfg.data
	sources := s.cfg.sources()
	if c.name == "resetgenebox" && (d == nil || sources.Path(spec.key) == "") {
		return c.fail("box rate configuration unavailable")
	}
	count := 0
	c.result = spec.failure
	if d != nil {
		n, err := d.ReloadTable(sources, spec.key)
		if err == nil {
			count = n
			c.result = "ok"
		}
	}
	c.target = fmt.Sprintf("records=%d", count)
	if strings.HasSuffix(c.name, "exp") {
		c.target = "table=" + c.name + " " + c.target
	}
	if spec.success == "" {
		return textPacket("Zd", c.name+": "+c.result)
	}
	if c.result != "ok" {
		return c.fail(c.result)
	}
	var out strings.Builder
	switch c.name {
	case "resettecharea":
		c.target = fmt.Sprintf("capacity=%d", count)
	case "resetgenebox":
		c.target = fmt.Sprintf("rates=%d", count)
		for _, r := range d.GeneRates {
			out.WriteString(textPacket("Zd", fmt.Sprintf("Rate %d   Wait %d", r[0], r[1])))
		}
	}
	return out.String() + textPacket("Zd", spec.success)
}
