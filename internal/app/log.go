package app

import (
	"errors"
	"log"
	"time"

	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

type eventLog struct{ logger *log.Logger }

func (l eventLog) print(format string, args ...any) {
	if l.logger != nil {
		l.logger.Printf(format, args...)
	}
}

func elapsed(start time.Time) time.Duration {
	if start.IsZero() {
		return 0
	}
	return time.Since(start).Round(time.Microsecond)
}

func (l eventLog) resourceProgress() func(string, *resource.Data) {
	start := time.Now()
	maps := 0
	return func(key string, d *resource.Data) {
		switch key {
		case "badmsgtxtfile":
			l.print("[资源] 游戏消息 %d，特殊消息 %d，耗时 %s", len(d.Messages), len(d.BadMessages), elapsed(start))
		case "passivefile":
			s := d.Skills
			l.print("[资源] 职业 %d，职业系 %d，技能 %d，招式 %d，耗时 %s", len(s.Jobs), len(s.Ancestry), len(s.Skills), len(s.Techs), elapsed(start))
		case "itemautofile":
			l.print("[资源] 物品模板 %d，自动物品 %d，耗时 %s", len(d.Items.Templates), len(d.Items.Auto), elapsed(start))
		case "itemmaterialextfile":
			l.print("[资源] 配方 %d，材料 %d，耗时 %s", len(d.Crafting.Recipes), len(d.Crafting.Materials), elapsed(start))
		case "enemymsgfile":
			e := d.Enemies
			l.print("[资源] 怪物基础资料 %d，敌人 %d，敌群 %d，AI %d，耗时 %s", len(e.Bases), len(e.Enemies), len(e.Groups), len(e.AI), elapsed(start))
		case "loginpointfile":
			points := 0
			for _, group := range d.Travel.Points {
				points += len(group)
			}
			l.print("[资源] 辅助资源含船只 %d，港口 %d，登录点 %d，套装 %d，耗时 %s", len(d.Travel.Ships), len(d.Travel.Harbors), points, len(d.Crafting.Suits), elapsed(start))
		case "dungeonconffile":
			l.print("[资源] 迷宫模板 %d 个（含地图配置加载），耗时 %s", len(d.Dungeon.Configs), elapsed(start))
		case "mapdir":
			maps = len(d.Maps)
			l.print("[资源] 普通地图 %d 张，耗时 %s", maps, elapsed(start))
		case "materialmapdir":
			l.print("[资源] 素材地图 %d 张，耗时 %s", len(d.Maps)-maps, elapsed(start))
		case "encountfile":
			l.print("[资源] 遇敌配置 %d，耗时 %s", len(d.Encounters), elapsed(start))
		case "houseroomfile":
			l.print("[资源] NPC %d，传送点 %d，技能区域 %d，房间 %d，耗时 %s", len(d.NPCs), len(d.Warps), len(d.Areas), len(d.Rooms), elapsed(start))
		default:
			return
		}
		start = time.Now()
	}
}

func (l eventLog) registration(serial int32, status string) {
	result := map[string]string{
		"ok": "成功", "duplicate": "账号不可用", "invalid": "格式错误",
		"busy": "服务繁忙", "disabled": "注册未开放", "limit": "达到注册上限",
		"cooldown": "注册间隔不足", "error": "处理失败",
	}[status]
	if result == "" {
		result = "未知结果"
	}
	l.print("[注册] 会话 %d，%s", serial, result)
}

func businessError(err error) string {
	var locked storage.AccountLocked
	switch {
	case errors.Is(err, storage.ErrAccountVersion):
		return "账号版本不符"
	case errors.Is(err, storage.ErrRejected):
		return "账号验证未通过"
	case errors.Is(err, storage.ErrIPLimit):
		return "同一地址登录数已达上限"
	case errors.As(err, &locked):
		return "账号已锁定"
	case errors.Is(err, storage.ErrDuplicateName):
		return "角色名重复"
	case errors.Is(err, storage.ErrCharacterMissing):
		return "角色不存在"
	case errors.Is(err, storage.ErrConflict):
		return "数据冲突"
	default:
		return "处理异常"
	}
}

func jobLabel(kind jobKind) string {
	switch kind {
	case jobShortcut:
		return "快捷栏保存"
	case jobGuildChange:
		return "家族成员和职务变更"
	case jobAUTH:
		return "登录认证"
	case jobSELECT:
		return "选择角色"
	case jobDELETE:
		return "删除角色"
	case jobCREATE:
		return "创建角色"
	case jobREGISTER:
		return "账号注册"
	case jobCHECKPOINT:
		return "检查点存档"
	case jobSAVE:
		return "离线存档"
	case jobUNLOCK_SELECTION:
		return "解除选角锁"
	default:
		if kind.valid() {
			return contracts[kind].name
		}
		return "未知任务"
	}
}
