CREATE TABLE IF NOT EXISTS `tbl_guild_dissolution` (
  `operationID` int NOT NULL AUTO_INCREMENT,
  `guildID` int NOT NULL,
  `globalID` int NOT NULL,
  `lastAccess` int NOT NULL,
  `reviewStatus` tinyint NOT NULL DEFAULT 0 COMMENT '0 pending, 1 matched, 2 conflict',
  PRIMARY KEY (`operationID`),
  KEY `idx_guild_status` (`guildID`,`reviewStatus`),
  KEY `idx_global_access` (`globalID`,`lastAccess`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

INSERT INTO `tbl_user` (`CdKey`, `AccountID`, `AccountPassWord`, `EnableFlg`, `UseFlg`, `TrialFlg`)
SELECT a.id, a.id, a.password_hash, 1, 1, 8
FROM (
  SELECT 'test02' AS id, 'md5:5f00f262789f2818ed02e7d86e31ebf0' AS password_hash
  UNION ALL
  SELECT 'test03', 'md5:40d2de88b3ddd63f1df62f645039e315'
) AS a
WHERE NOT EXISTS (
  SELECT 1 FROM `tbl_user` AS u WHERE u.`CdKey` = a.id OR u.`AccountID` = a.id
);

CREATE TABLE IF NOT EXISTS `tbl_registration_quota` (
  `source_ip` varchar(45) CHARACTER SET ascii NOT NULL,
  `last_success` bigint NOT NULL DEFAULT 0,
  `daily_count` int NOT NULL DEFAULT 0,
  PRIMARY KEY (`source_ip`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `tbl_character_shortcut` (
  `CdKey` char(32) NOT NULL,
  `RegistNumber` int NOT NULL,
  `Slot` tinyint unsigned NOT NULL,
  `Type` tinyint unsigned NOT NULL,
  `ItemId` int NOT NULL,
  PRIMARY KEY (`CdKey`,`RegistNumber`,`Slot`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
