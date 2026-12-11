#include "PcHud.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

#include "Game.h"
#include "Font.h"
#include "Util.h"
#include "../Settings.h"
#include "../GameSA/include/Enums/WidgetIDs.h"

extern sa::CPlayerInfo* WORLD_PLAYERS;
extern Game* pGame;

namespace {

// Height-normalized 448p layout so widescreen phones (16:9 / 20:9 / 21:9) preserve
// exact PC GTA:SA HUD aspect ratio without horizontal stretching or gaps.
constexpr float kDefaultHudHeight = 448.0f;

constexpr float kHudRightMargin = 24.0f;
constexpr float kHudTopMargin = 16.0f;

constexpr float kWeaponIconWidth = 54.0f;
constexpr float kWeaponIconHeight = 54.0f;
constexpr float kBarGap = -1.0f;
constexpr float kBarWidth = 60.0f;
constexpr float kBarHeight = 9.0f;
constexpr float kBarSpacing = 3.5f;
constexpr float kTotalHudWidth = kWeaponIconWidth + kBarGap + kBarWidth;

constexpr float kClockScaleX = 0.72f;
constexpr float kClockScaleY = 1.18f;

// Calibrated against libGTASA.so Mobile CFont so $00000000 aligns cleanly
// from the visible left edge of the Weapon Box to the right edge of the Health Bar.
constexpr float kMoneyScaleX = 0.85f;
constexpr float kMoneyScaleY = 1.48f;
constexpr float kMoneyTopGap = -3.5f;

constexpr float kAmmoScaleX = 0.56f;
constexpr float kAmmoScaleY = 0.96f;
constexpr float kAmmoBottomOffset = 13.0f;

constexpr float kWantedTopGap = 21.0f;
constexpr float kWantedStarSpacing = 17.0f;
constexpr float kWantedScaleX = 0.80f;
constexpr float kWantedScaleY = 1.38f;

constexpr int kNumWantedStars = 6;
constexpr uint32_t kWantedFlashTimeMs = 2000;
constexpr int kHealthFlashLevel = 10;
constexpr uint32_t kBreathLingerTimeMs = 500;
constexpr int32_t kMaxAmmoShown = 9999;
constexpr int16_t kNoClipSize = 1000;
constexpr int32_t kFlamethrowerAmmoScale = 10;

constexpr int16_t kHudFlashArmour = 3;
constexpr int16_t kHudFlashHealth = 4;
constexpr int16_t kHudFlashBreath = 10;

constexpr uint8_t kFontStyleBank = 0;
constexpr uint8_t kFontStyleStandard = 1;
constexpr uint8_t kFontStyleHeading = 3;

constexpr uint8_t kOrientCentre = 0;
constexpr uint8_t kOrientRight = 2;

constexpr int32_t kFireTypeUse = 5;
constexpr int32_t kWeaponSlotMelee = 1;

constexpr uint32_t kStatModifierBreathUnderwater = 9;

constexpr uintptr_t kWidgetScreenRectOffset = VER_x32 ? 0x20 : 0x2C;
constexpr uintptr_t kWidgetColorAlphaOffset = VER_x32 ? 76 : 88;
constexpr uintptr_t kWidgetEnabledOffset = VER_x32 ? 77 : 89;
constexpr uintptr_t kWidgetSwipePtrOffset = VER_x32 ? 0x88 : 0x98;
constexpr uintptr_t kSwipeWidgetHitRectOffset = VER_x32 ? 0x0C : 0x18;
constexpr uintptr_t kWidgetPlayerInfoWeaponRectOffset = VER_x32 ? 0x98 : 0xAC;

struct HudScreenMetrics {
	float screenW;
	float screenH;
	float unit;

	float s(float v) const { return v * unit; }
	float hudRight() const { return screenW - s(kHudRightMargin); }
	float hudLeft() const { return hudRight() - s(kTotalHudWidth); }
	float barLeft() const { return hudRight() - s(kBarWidth); }
};

HudScreenMetrics getScreenMetrics()
{
	const float w = static_cast<float>(sa::RsGlobal->screenWidth);
	const float h = static_cast<float>(sa::RsGlobal->screenHeight);
	return {w, h, h / kDefaultHudHeight};
}

sa::CRect computeWeaponRect(const HudScreenMetrics& m)
{
	const float left = m.hudLeft();
	const float top = m.s(kHudTopMargin);
	const float width = m.s(kWeaponIconWidth);
	const float height = m.s(kWeaponIconHeight);
	return sa::CRect(left, top, left + width, top + height);
}

uint8_t scaleAlpha(uint8_t baseAlpha, float factor)
{
	const float v = std::clamp(static_cast<float>(baseAlpha) * factor, 0.0f, 255.0f);
	return static_cast<uint8_t>(v);
}

void drawSpriteRect(const sa::CRect& rect, const RGBA& color)
{
	Memory::callFunction("_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA", &rect, &color);
}

void drawSpriteTexture(RwTexture* texture, const sa::CRect& rect, const RGBA& color)
{
	if (!texture) return;
	// sa::CSprite2d in libGTASA.so is a single RwTexture* field with no virtual table.
	// Pass a trivial struct so ~CSprite2d() never destroys the engine's cached texture.
	struct SpriteRef {
		RwTexture* pTexture;
	} sprite{texture};
	Memory::callFunction("_ZN9CSprite2d4DrawERK5CRectRK5CRGBA", &sprite, &rect, &color);
}

void drawBarChart(float x, float y, float w, float h, float value, bool border, const RGBA& color, float unit)
{
	const float clamped = std::clamp(value, 0.0f, 100.0f);
	const float fillRight = std::min(x + clamped / 100.0f * w, x + w);

	const sa::CRect fillRect(x, y, fillRight, y + h);
	drawSpriteRect(fillRect, color);

	const RGBA bgColor(
		static_cast<uint8_t>(color.R * 2 / 5),
		static_cast<uint8_t>(color.G * 2 / 5),
		static_cast<uint8_t>(color.B * 2 / 5),
		color.A);
	const sa::CRect bgRect(fillRight, y, x + w, y + h);
	drawSpriteRect(bgRect, bgColor);

	if (border) {
		const float borderW = std::max(1.5f * unit, 1.5f);
		const RGBA black(0, 0, 0, color.A);
		drawSpriteRect(sa::CRect(x, y, x + w, y + borderW), black);
		drawSpriteRect(sa::CRect(x, y + h - borderW, x + w, y + h), black);
		drawSpriteRect(sa::CRect(x, y, x + borderW, y + h), black);
		drawSpriteRect(sa::CRect(x + w - borderW, y, x + w, y + h), black);
	}
}

bool shouldFlashFrame(uint32_t timeMs, uint32_t periodFrames)
{
	// Match PC 25fps blink cadence (40ms per frame) independently of client FPS.
	return ((timeMs / 40u) & periodFrames) != 0u;
}

RwTexture* findWeaponIconTexture(int32_t modelId)
{
	sa::CBaseModelInfo* modelInfo = GetModelInfoByID(modelId);
	if (!modelInfo) return nullptr;

	static bool s_gta3Registered = false;
	if (!s_gta3Registered) {
		if (auto* gta3Db = sa::TextureDatabaseRuntime::GetDatabase("gta3")) {
			sa::TextureDatabaseRuntime::Register(gta3Db);
			s_gta3Registered = true;
		}
	}

	char modelName[32]{};
	std::snprintf(modelName, sizeof(modelName), "%.21s", reinterpret_cast<const char*>(modelInfo->m_modelName));

	char texName[64]{};
	std::snprintf(texName, sizeof(texName), "%sicon", modelName);
	if (RwTexture* tex = sa::TextureDatabaseRuntime::GetTexture(texName)) {
		return tex;
	}

	// Fallback to RwTextureRead (e.g. TXD-backed weapon icons) cached per modelId
	// to avoid incrementing refcount every frame.
	static std::unordered_map<int32_t, RwTexture*> s_txdIconCache;
	if (auto it = s_txdIconCache.find(modelId); it != s_txdIconCache.end()) {
		return it->second;
	}

	RwTexture* tex = RwTextureRead(texName, "");
	if (!tex) {
		for (char& ch : modelName) {
			if (!ch) break;
			ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
		}
		std::snprintf(texName, sizeof(texName), "%sicon", modelName);
		tex = sa::TextureDatabaseRuntime::GetTexture(texName);
		if (!tex) {
			tex = RwTextureRead(texName, "");
		}
	}
	s_txdIconCache[modelId] = tex;
	return tex;
}

void drawWeaponIcon(sa::CPed* pPed, const sa::CRect& rectWeapon, uint8_t alpha)
{
	const uint8_t slot = pPed->m_nActiveWeaponSlot;
	const sa::eWeaponType weaponType = (slot < 13) ? pPed->m_aWeapons[slot].dwType : sa::WEAPONTYPE_UNARMED;

	uintptr_t weaponInfo = Memory::callFunction<uintptr_t>(
		"_ZN11CWeaponInfo13GetWeaponInfoE11eWeaponTypea",
		static_cast<int32_t>(weaponType), static_cast<int8_t>(1));

	const int32_t modelId = weaponInfo ? *reinterpret_cast<int32_t*>(weaponInfo + 0x0C) : -1;
	RwTexture* iconTex = (modelId > 0) ? findWeaponIconTexture(modelId) : nullptr;

	if (!iconTex) {
		if (auto** hudSprites = g_saSym->GetSymbol<RwTexture**>("_ZN4CHud7SpritesE")) {
			iconTex = hudSprites[0]; // HUD_FIST
		}
	}

	if (iconTex) {
		drawSpriteTexture(iconTex, rectWeapon, RGBA(255, 255, 255, alpha));
	}
}

void drawWeaponAmmo(sa::CPed* pPed, const HudScreenMetrics& m, const sa::CRect& rectWeapon, float weaponTop, float weaponBottom, uint8_t alpha)
{
	const uint8_t slot = pPed->m_nActiveWeaponSlot;
	if (slot >= 13) return;

	const sa::CWeapon& weapon = pPed->m_aWeapons[slot];
	const sa::eWeaponType weaponType = weapon.dwType;

	if (weaponType == sa::WEAPONTYPE_UNARMED ||
		weaponType == sa::WEAPONTYPE_DETONATOR ||
		(weaponType >= sa::WEAPONTYPE_DILDO1 && weaponType < sa::WEAPONTYPE_GRENADE) ||
		weaponType == sa::WEAPONTYPE_PARACHUTE) {
		return;
	}

	uintptr_t weaponInfoStd = Memory::callFunction<uintptr_t>(
		"_ZN11CWeaponInfo13GetWeaponInfoE11eWeaponTypea",
		static_cast<int32_t>(weaponType), static_cast<int8_t>(1));
	if (!weaponInfoStd) return;

	const int32_t fireType = *reinterpret_cast<int32_t*>(weaponInfoStd + 0x00);
	const int32_t weaponSlot = *reinterpret_cast<int32_t*>(weaponInfoStd + 0x14);
	if (fireType == kFireTypeUse || weaponSlot <= kWeaponSlotMelee) {
		return;
	}

	if (Memory::callFunction<bool>("_ZN7CDarkel13FrenzyOnGoingEv")) {
		return;
	}

	const int8_t skill = Memory::callFunction<int8_t>("_ZN4CPed14GetWeaponSkillEv", pPed);
	uintptr_t weaponInfoSkill = Memory::callFunction<uintptr_t>(
		"_ZN11CWeaponInfo13GetWeaponInfoE11eWeaponTypea",
		static_cast<int32_t>(weaponType), skill);
	const int16_t clipSize = weaponInfoSkill
		? *reinterpret_cast<int16_t*>(weaponInfoSkill + 0x20)
		: *reinterpret_cast<int16_t*>(weaponInfoStd + 0x20);

	const int32_t totalAmmo = static_cast<int32_t>(weapon.dwAmmo);
	const int32_t ammoInClip = static_cast<int32_t>(weapon.dwAmmoInClip);
	const int32_t reserveAmmo = std::min<int32_t>(kMaxAmmoShown, totalAmmo - ammoInClip);
	if (reserveAmmo == kMaxAmmoShown) {
		return;
	}

	char ammoBuf[32]{};
	if (clipSize > 1 && clipSize < kNoClipSize) {
		if (weaponType == sa::WEAPONTYPE_FLAMETHROWER) {
			std::snprintf(ammoBuf, sizeof(ammoBuf), "%d-%d",
				std::max<int32_t>(0, reserveAmmo / kFlamethrowerAmmoScale),
				std::max<int32_t>(0, ammoInClip / kFlamethrowerAmmoScale));
		}
		else {
			std::snprintf(ammoBuf, sizeof(ammoBuf), "%d-%d",
				std::max<int32_t>(0, reserveAmmo),
				std::max<int32_t>(0, ammoInClip));
		}
	}
	else {
		std::snprintf(ammoBuf, sizeof(ammoBuf), "%d", std::max<int32_t>(0, totalAmmo));
	}

	RGBA dropColor(0, 0, 0, alpha);
	RGBA textColor(172, 203, 241, alpha); // HUD_COLOUR_LIGHTBLUE

	CFont::SetBackground(0, 0);
	CFont::SetScale(m.s(kAmmoScaleX), m.s(kAmmoScaleY));
	CFont::SetOrientation(kOrientCentre);
	CFont::SetCentreSize(m.screenW);
	CFont::SetProportional(1);
	CFont::SetDropShadowPosition(0);
	CFont::SetEdge(2);
	CFont::SetDropColor(&dropColor);
	CFont::SetFontStyle(kFontStyleStandard);
	CFont::SetColor(&textColor);

	const float textX = rectWeapon.left + (rectWeapon.right - rectWeapon.left) * 0.5f;
	const float textY = std::max(weaponTop, weaponBottom - m.s(kAmmoBottomOffset));
	CFont::PrintString(textX, textY, ammoBuf);
	CFont::SetEdge(0);
}

void drawWantedStars(const sa::CPlayerInfo& playerInfo, const HudScreenMetrics& m, float moneyY, uint8_t alpha)
{
	uintptr_t pWanted = reinterpret_cast<uintptr_t>(playerInfo.m_pPed->m_pPlayerData ? playerInfo.m_pPed->m_pPlayerData->m_pWanted : nullptr);
	if (!pWanted) {
		pWanted = Memory::callFunction<uintptr_t>("_Z16FindPlayerWantedi", -1);
	}
	if (!pWanted) return;

	const int32_t wantedLevel = *reinterpret_cast<int32_t*>(pWanted + 0x2C);
	const int32_t wantedParole = *reinterpret_cast<int32_t*>(pWanted + 0x30);
	const uint32_t lastChanged = *reinterpret_cast<uint32_t*>(pWanted + 0x0C);

	static int32_t s_lastWanted = 0;
	bool waitFrame = true;
	if (s_lastWanted != wantedLevel) {
		s_lastWanted = wantedLevel;
		waitFrame = false;
	}

	if (!((wantedLevel > 0 && waitFrame) || wantedParole > 0)) {
		return;
	}

	const auto* pTimerMs = g_saSym->GetSymbol<uint32_t*>("_ZN6CTimer22m_snTimeInMillisecondsE");
	const uint32_t nowMs = pTimerMs ? *pTimerMs : 0u;
	const bool flash4 = shouldFlashFrame(nowMs, 4u);

	CFont::SetBackground(0, 0);
	CFont::SetOrientation(kOrientRight);
	CFont::SetRightJustifyWrap(0.0f);
	CFont::SetProportional(1);
	CFont::SetFontStyle(kFontStyleBank);
	CFont::SetDropShadowPosition(0);

	float textX = m.hudRight();
	const float baseY = moneyY + m.s(kWantedTopGap);

	for (int32_t starIdx = 0; starIdx < kNumWantedStars; ++starIdx) {
		RGBA dropColor(0, 0, 0, alpha);
		CFont::SetEdge(1);
		CFont::SetDropColor(&dropColor);
		CFont::SetScale(m.s(kWantedScaleX), m.s(kWantedScaleY));

		if (wantedLevel > starIdx &&
			((nowMs - lastChanged) > kWantedFlashTimeMs || flash4)) {
			RGBA yellow(144, 98, 16, alpha); // HUD_COLOUR_YELLOW
			CFont::SetColor(&yellow);
			CFont::PrintString(textX, baseY, "]");
		}
		else if (wantedParole > starIdx && flash4) {
			RGBA dimYellow(115, 78, 13, alpha);
			CFont::SetColor(&dimYellow);
			CFont::PrintString(textX, baseY, "]");
		}
		else if (wantedLevel <= starIdx) {
			RGBA outlineColor(0, 0, 0, scaleAlpha(alpha, 0.7f));
			CFont::SetEdge(0);
			CFont::SetColor(&outlineColor);
			CFont::SetScale(m.s(kWantedScaleX) * 1.2f, m.s(kWantedScaleY) * 1.2f);
			CFont::PrintString(textX, baseY - m.s(2.0f), "]");
		}

		textX -= m.s(kWantedStarSpacing);
	}

	CFont::SetEdge(0);
}

void drawPcPlayerInfo(uintptr_t widgetPtr)
{
	if (!sa::RsGlobal || sa::RsGlobal->screenWidth <= 0 || sa::RsGlobal->screenHeight <= 0) return;
	if (!WORLD_PLAYERS) return;

	const auto* pPlayerInFocus = g_saSym->GetSymbol<uint8_t*>("_ZN6CWorld13PlayerInFocusE");
	const uint8_t playerIdx = (pPlayerInFocus && *pPlayerInFocus < PLAYER_PED_SLOTS) ? *pPlayerInFocus : 0;

	const sa::CPlayerInfo& playerInfo = WORLD_PLAYERS[playerIdx];
	sa::CPed* pPed = playerInfo.m_pPed;
	if (!pPed) return;

	const uint8_t rawAlpha = *reinterpret_cast<uint8_t*>(widgetPtr + kWidgetColorAlphaOffset);
	if (rawAlpha == 0) return;
	// Mobile CWidget caps idle alpha around ~190; normalize to full 255 for crisp PC HUD opacity while preserving fade-out.
	const uint8_t widgetAlpha = static_cast<uint8_t>(std::min<int>(255, (static_cast<int>(rawAlpha) * 255) / 190));

	const HudScreenMetrics m = getScreenMetrics();
	const float weaponTop = m.s(kHudTopMargin);
	const float weaponBottom = weaponTop + m.s(kWeaponIconHeight);
	const sa::CRect rectWeapon = computeWeaponRect(m);

	const float maxHealth = std::max(pPed->m_fMaxHealth > 1.0f ? pPed->m_fMaxHealth : 100.0f, pPed->m_fHealth);
	const float maxArmour = playerInfo.MaxArmour > 0 ? static_cast<float>(playerInfo.MaxArmour) : 100.0f;

	const auto* pTimerMs = g_saSym->GetSymbol<uint32_t*>("_ZN6CTimer22m_snTimeInMillisecondsE");
	const uint32_t nowMs = pTimerMs ? *pTimerMs : 0u;
	const bool flash8 = shouldFlashFrame(nowMs, 8u);

	const auto* pItemToFlash = g_saSym->GetSymbol<int16_t*>("_ZN4CHud13m_ItemToFlashE");
	const int16_t itemToFlash = pItemToFlash ? *pItemToFlash : -1;

	// Clock (top-right above bars, only drawn when enabled by the server)
	if (pGame && pGame->IsClockEnabled()) {
		const auto* pHours = g_saSym->GetSymbol<uint8_t*>("_ZN6CClock18ms_nGameClockHoursE");
		const auto* pMins = g_saSym->GetSymbol<uint8_t*>("_ZN6CClock20ms_nGameClockMinutesE");
		const uint8_t hours = pHours ? *pHours : 0;
		const uint8_t mins = pMins ? *pMins : 0;

		char clockBuf[16]{};
		std::snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", hours, mins);

		RGBA dropColor(0, 0, 0, widgetAlpha);
		RGBA clockColor(225, 225, 225, widgetAlpha);

		CFont::SetBackground(0, 0);
		CFont::SetScale(m.s(kClockScaleX), m.s(kClockScaleY));
		CFont::SetProportional(0);
		CFont::SetFontStyle(kFontStyleHeading);
		CFont::SetOrientation(kOrientRight);
		CFont::SetRightJustifyWrap(0.0f);
		CFont::SetDropShadowPosition(0);
		CFont::SetEdge(2);
		CFont::SetDropColor(&dropColor);
		CFont::SetColor(&clockColor);
		CFont::PrintString(m.hudRight(), weaponTop, clockBuf);
		CFont::SetEdge(0);
	}

	const float barX = m.barLeft();
	const float barW = m.s(kBarWidth);
	const float barH = m.s(kBarHeight);
	const float stepY = barH + m.s(kBarSpacing);

	// Bottom of Health Bar sits cleanly alongside the lower portion of Weapon Box, just like PC HUD.
	const float healthY = weaponBottom - barH - m.s(6.0f);
	float nextBarY = healthY - stepY;

	// Breath bar (directly above health bar while swimming / drowning)
	bool showBreath = false;
	float breathPct = 100.0f;
	if (pPed->m_pIntelligence && pPed->m_pPlayerData) {
		static uint32_t s_lastBreathTime = 0;
		const bool isSwimming = Memory::callFunction<uintptr_t>("_ZNK16CPedIntelligence11GetTaskSwimEv", pPed->m_pIntelligence) != 0;
		const bool inDrowningVehicle = pPed->bInVehicle && pPed->pVehicle &&
			pPed->pVehicle->physicalFlags.bSubmergedInWater &&
			pPed->pVehicle->m_nVehicleFlags.bIsDrowning;
		float maxBreath = Memory::callFunction<float>(
			"_ZN6CStats24GetFatAndMuscleModifierE17eStatModAbilities",
			kStatModifierBreathUnderwater);
		if (maxBreath <= 0.0f) maxBreath = 1000.0f;

		const bool breathLowAndLingering =
			(pPed->m_pPlayerData->m_fBreath < maxBreath) &&
			((nowMs - s_lastBreathTime) < kBreathLingerTimeMs);

		if (isSwimming || inDrowningVehicle || breathLowAndLingering) {
			s_lastBreathTime = nowMs;
			showBreath = true;
			breathPct = (pPed->m_pPlayerData->m_fBreath / maxBreath) * 100.0f;
		}
	}

	if (showBreath) {
		if (itemToFlash != kHudFlashBreath || flash8) {
			const RGBA lightBlueColor(172, 203, 241, widgetAlpha);
			drawBarChart(barX, nextBarY, barW, barH, breathPct, true, lightBlueColor, m.unit);
		}
		nextBarY -= stepY;
	}

	// Armour bar (above breath / health)
	if (pPed->m_fArmour > 1.0f && (itemToFlash != kHudFlashArmour || flash8)) {
		const float armourPct = pPed->m_fArmour / maxArmour * 100.0f;
		const RGBA whiteColor(225, 225, 225, widgetAlpha);
		drawBarChart(barX, nextBarY, barW, barH, armourPct, true, whiteColor, m.unit);
	}

	// Health bar (full width slot next to lower half of Weapon Box)
	if ((itemToFlash != kHudFlashHealth || flash8) &&
		(static_cast<int32_t>(pPed->m_fHealth) >= kHealthFlashLevel || flash8)) {
		const float healthPct = pPed->m_fHealth * 100.0f / maxHealth;
		const RGBA redColor(180, 25, 29, widgetAlpha);
		drawBarChart(barX, healthY, barW, barH, healthPct, true, redColor, m.unit);
	}

	// Money ($00000000 zero-padded, spanning full HUD width below Weapon Box + Health Bar)
	const float moneyY = weaponBottom + m.s(kMoneyTopGap);
	{
		const int32_t score = playerInfo.DisplayScore;
		char moneyBuf[32]{};
		RGBA moneyColor;
		if (score >= 0) {
			moneyColor = RGBA(57, 109, 48, widgetAlpha);
			std::snprintf(moneyBuf, sizeof(moneyBuf), "$%08lld", static_cast<long long>(score));
		}
		else {
			moneyColor = RGBA(180, 25, 29, widgetAlpha);
			const long long absScore = -static_cast<long long>(score);
			std::snprintf(moneyBuf, sizeof(moneyBuf), "-$%07lld", absScore);
		}

		RGBA dropColor(0, 0, 0, widgetAlpha);
		CFont::SetProportional(0);
		CFont::SetBackground(0, 0);
		CFont::SetScale(m.s(kMoneyScaleX), m.s(kMoneyScaleY));
		CFont::SetOrientation(kOrientRight);
		CFont::SetRightJustifyWrap(0.0f);
		CFont::SetFontStyle(kFontStyleHeading);
		CFont::SetDropShadowPosition(0);
		CFont::SetEdge(2);
		CFont::SetDropColor(&dropColor);
		CFont::SetColor(&moneyColor);
		CFont::PrintString(m.hudRight(), moneyY, moneyBuf);
		CFont::SetEdge(0);
	}

	// Weapon / Fist icon & Ammo
	drawWeaponIcon(pPed, rectWeapon, widgetAlpha);
	drawWeaponAmmo(pPed, m, rectWeapon, weaponTop, weaponBottom, widgetAlpha);

	// Wanted stars
	drawWantedStars(playerInfo, m, moneyY, widgetAlpha);
}

DECL_HOOK(void, CWidgetPlayerInfo_Update, uintptr_t _this)
{
	CWidgetPlayerInfo_Update(_this);

	if (!_this || !sa::RsGlobal || sa::RsGlobal->screenWidth <= 0 || sa::RsGlobal->screenHeight <= 0) {
		return;
	}

	// Synchronize m_RectScreen, m_RectWeapon (0xAC arm64 / 0x98 arm32), and m_pSwipeWidget
	// with our PC weapon/fist box using GTA:SA Mobile CRect memory order {left, bottom, right, top}
	// so both tap-to-switch and left/right swipe weapon cycling hit our icon accurately.
	const HudScreenMetrics m = getScreenMetrics();
	const float weaponLeft = m.hudLeft();
	const float weaponTop = m.s(kHudTopMargin);
	const float weaponRight = weaponLeft + m.s(kWeaponIconWidth);
	const float weaponBottom = weaponTop + m.s(kWeaponIconHeight);

	auto writeRect = [](uintptr_t addr, float left, float bottom, float right, float top) {
		float* f = reinterpret_cast<float*>(addr);
		f[0] = left;
		f[1] = bottom;
		f[2] = right;
		f[3] = top;
	};

	writeRect(_this + kWidgetScreenRectOffset, weaponLeft, weaponBottom + m.s(22.0f), m.hudRight(), weaponTop);
	writeRect(_this + kWidgetPlayerInfoWeaponRectOffset, weaponLeft, weaponBottom, weaponRight, weaponTop);

	if (uintptr_t swipeWidget = *reinterpret_cast<uintptr_t*>(_this + kWidgetSwipePtrOffset)) {
		const float cx = (weaponLeft + weaponRight) * 0.5f;
		const float cy = (weaponTop + weaponBottom) * 0.5f;
		const float half = std::fabs(weaponRight - weaponLeft) * 0.52f;
		writeRect(swipeWidget + kSwipeWidgetHitRectOffset, cx - half, cy + half, cx + half, cy - half);
	}
}

DECL_HOOK(void, CWidgetPlayerInfo_Draw, uintptr_t _this)
{
	if (!_this) return;

	if (!Settings::showGtaHud()) {
		return;
	}

	if (auto* pWantsHud = g_saSym->GetSymbol<bool*>("_ZN4CHud19m_Wants_To_Draw_HudE")) {
		if (!*pWantsHud) return;
	}

	// Preserve stock AdjustableHUD editor and casino wager mode when active.
	if (auto* pAdjInst = g_saSym->GetSymbol<uintptr_t*>("_ZN14CAdjustableHUD11m_pInstanceE")) {
		if (*pAdjInst) {
			CWidgetPlayerInfo_Draw(_this);
			return;
		}
	}

	if (uintptr_t* widgets = GetTouchWidgets()) {
		uintptr_t wager = widgets[sa::WidgetIDs::WIDGET_WAGER];
		if (wager && *reinterpret_cast<uint8_t*>(wager + kWidgetEnabledOffset)) {
			CWidgetPlayerInfo_Draw(_this);
			return;
		}
	}

	if (!Memory::callFunction<bool>("_ZN17CWidgetPlayerInfo23PassesDisplayConditionsEv", _this)) {
		return;
	}

	const bool hasGammaSet = g_saSym->GetSymbol("_Z12emu_GammaSeth") != nullptr;
	if (hasGammaSet) {
		Memory::callFunction("_Z12emu_GammaSeth", static_cast<uint8_t>(1));
	}

	drawPcPlayerInfo(_this);

	if (hasGammaSet) {
		Memory::callFunction("_Z12emu_GammaSeth", static_cast<uint8_t>(0));
	}
}

} // namespace

void PcHud::installHooks()
{
	spdlog::info("Installing PC HUD hooks...");
	HOOK("_ZN17CWidgetPlayerInfo6UpdateEv", CWidgetPlayerInfo_Update);
	HOOK("_ZN17CWidgetPlayerInfo4DrawEv", CWidgetPlayerInfo_Draw);
}
