#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>

using namespace geode::prelude;

// =====================================================================
//  BALANCE - edit these numbers to change the shop
// =====================================================================
namespace fire {
	// Upgrade 1: "Turbo"  (cost doubles and gain doubles every purchase)
	//   buy 1: 50 clicks  -> +2 clicks/s
	//   buy 2: 100 clicks -> +4 clicks/s
	//   buy 3: 200 clicks -> +8 clicks/s  ...
	constexpr int64_t TURBO_BASE_COST = 50;
	constexpr int64_t TURBO_BASE_GAIN = 2;
	constexpr int TURBO_MAX_LEVEL = 30;

	// Upgrade 2: "Auto Clicker" (+1 click/s each, cost x1.5 every purchase)
	//   buy 1: 100 clicks, buy 2: 150, buy 3: 225 ...
	constexpr int64_t AUTO_BASE_COST = 100;
	constexpr int64_t AUTO_GAIN = 1;
	constexpr int AUTO_MAX_LEVEL = 60;

	// ----- saved data -----
	inline int64_t getCount() { return Mod::get()->getSavedValue<int64_t>("fire-count", 0); }
	inline void setCount(int64_t v) { Mod::get()->setSavedValue<int64_t>("fire-count", v); }
	inline int getTurbo() { return static_cast<int>(Mod::get()->getSavedValue<int64_t>("turbo-level", 0)); }
	inline void setTurbo(int v) { Mod::get()->setSavedValue<int64_t>("turbo-level", v); }
	inline int getAuto() { return static_cast<int>(Mod::get()->getSavedValue<int64_t>("auto-level", 0)); }
	inline void setAuto(int v) { Mod::get()->setSavedValue<int64_t>("auto-level", v); }

	// ----- prices -----
	inline int64_t turboCost(int lvl) { return TURBO_BASE_COST << lvl; }
	inline int64_t turboGain(int lvl) { return TURBO_BASE_GAIN << lvl; }
	inline int64_t autoCost(int lvl) {
		int64_t c = AUTO_BASE_COST;
		for (int i = 0; i < lvl; i++) c = c * 3 / 2;
		return c;
	}

	inline int64_t clicksPerSecond() {
		int64_t total = 0;
		for (int i = 0; i < getTurbo(); i++) total += turboGain(i);
		total += static_cast<int64_t>(getAuto()) * AUTO_GAIN;
		return total;
	}

	// 1234567 -> "1,234,567"
	inline std::string formatNumber(int64_t n) {
		std::string s = std::to_string(n);
		std::string out;
		int count = 0;
		for (int i = static_cast<int>(s.size()) - 1; i >= 0; i--) {
			out.insert(out.begin(), s[i]);
			if (++count % 3 == 0 && i > 0 && s[i - 1] != '-') out.insert(out.begin(), ',');
		}
		return out;
	}
}

// =====================================================================
//  Ticker: gives the passive clicks every second and refreshes the counter
// =====================================================================
class FireTicker : public CCNode {
protected:
	CCLabelBMFont* m_label = nullptr;
	float m_second = 0.f;
	int64_t m_shown = -1;

	bool init(CCLabelBMFont* label) {
		if (!CCNode::init()) return false;
		m_label = label;
		this->scheduleUpdate();
		return true;
	}

	void update(float dt) override {
		m_second += dt;
		while (m_second >= 1.f) {
			m_second -= 1.f;
			auto cps = fire::clicksPerSecond();
			if (cps > 0) fire::setCount(fire::getCount() + cps);
		}
		auto c = fire::getCount();
		if (c != m_shown && m_label) {
			m_shown = c;
			m_label->setString(fire::formatNumber(c).c_str());
		}
	}

public:
	static FireTicker* create(CCLabelBMFont* label) {
		auto ret = new FireTicker();
		if (ret->init(label)) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

// =====================================================================
//  Shop popup
// =====================================================================
class ShopPopup : public geode::Popup {
protected:
	CCLabelBMFont* m_clicksLabel = nullptr;
	CCLabelBMFont* m_cpsLabel = nullptr;
	CCLabelBMFont* m_turboTitle = nullptr;
	CCLabelBMFont* m_turboDesc = nullptr;
	CCLabelBMFont* m_autoTitle = nullptr;
	CCLabelBMFont* m_autoDesc = nullptr;
	ButtonSprite* m_turboBtn = nullptr;
	ButtonSprite* m_autoBtn = nullptr;
	float m_timer = 0.f;

	CCLabelBMFont* addLabel(char const* text, char const* font, float scale, CCPoint offset, CCPoint anchor = CCPoint{ .5f, .5f }) {
		auto label = CCLabelBMFont::create(text, font);
		label->setScale(scale);
		label->setAnchorPoint(anchor);
		m_mainLayer->addChildAtPosition(label, Anchor::Center, offset);
		return label;
	}

	void addRowBackground(CCPoint offset) {
		auto bg = CCLayerColor::create({ 0, 0, 0, 90 }, 330.f, 52.f);
		bg->ignoreAnchorPointForPosition(false);
		bg->setAnchorPoint(CCPoint{ .5f, .5f });
		m_mainLayer->addChildAtPosition(bg, Anchor::Center, offset);
	}

	bool init() override {
		if (!Popup::init(360.f, 240.f)) return false;

		addLabel("Shop", "goldFont.fnt", .9f, CCPoint{ 0.f, 98.f });
		m_clicksLabel = addLabel("", "bigFont.fnt", .6f, CCPoint{ 0.f, 68.f });

		// Turbo row
		addRowBackground(CCPoint{ 0.f, 20.f });
		m_turboTitle = addLabel("", "goldFont.fnt", .6f, CCPoint{ -155.f, 30.f }, CCPoint{ 0.f, .5f });
		m_turboDesc = addLabel("", "chatFont.fnt", .6f, CCPoint{ -155.f, 10.f }, CCPoint{ 0.f, .5f });
		m_turboBtn = ButtonSprite::create("Buy", "bigFont.fnt", "GJ_button_01.png", .8f);
		m_turboBtn->setScale(.7f);
		auto turboItem = CCMenuItemSpriteExtra::create(m_turboBtn, this, menu_selector(ShopPopup::onBuyTurbo));
		m_buttonMenu->addChildAtPosition(turboItem, Anchor::Center, CCPoint{ 115.f, 20.f });

		// Auto clicker row
		addRowBackground(CCPoint{ 0.f, -45.f });
		m_autoTitle = addLabel("", "goldFont.fnt", .6f, CCPoint{ -155.f, -35.f }, CCPoint{ 0.f, .5f });
		m_autoDesc = addLabel("", "chatFont.fnt", .6f, CCPoint{ -155.f, -55.f }, CCPoint{ 0.f, .5f });
		m_autoBtn = ButtonSprite::create("Buy", "bigFont.fnt", "GJ_button_01.png", .8f);
		m_autoBtn->setScale(.7f);
		auto autoItem = CCMenuItemSpriteExtra::create(m_autoBtn, this, menu_selector(ShopPopup::onBuyAuto));
		m_buttonMenu->addChildAtPosition(autoItem, Anchor::Center, CCPoint{ 115.f, -45.f });

		m_cpsLabel = addLabel("", "chatFont.fnt", .8f, CCPoint{ 0.f, -97.f });

		this->refresh();
		this->scheduleUpdate();
		return true;
	}

	void update(float dt) override {
		m_timer += dt;
		if (m_timer >= .2f) {
			m_timer = 0.f;
			this->refresh();
		}
	}

	void refresh() {
		m_clicksLabel->setString(fmt::format("Clicks: {}", fire::formatNumber(fire::getCount())).c_str());
		m_cpsLabel->setString(fmt::format("Total: {} clicks per second", fire::formatNumber(fire::clicksPerSecond())).c_str());

		int t = fire::getTurbo();
		if (t >= fire::TURBO_MAX_LEVEL) {
			m_turboTitle->setString(fmt::format("Turbo  (Lv. {})", t).c_str());
			m_turboDesc->setString("MAX LEVEL");
			m_turboBtn->setString("MAX");
		} else {
			m_turboTitle->setString(fmt::format("Turbo  (Lv. {})", t).c_str());
			m_turboDesc->setString(fmt::format("+{} clicks per second", fire::formatNumber(fire::turboGain(t))).c_str());
			m_turboBtn->setString(fire::formatNumber(fire::turboCost(t)).c_str());
		}

		int a = fire::getAuto();
		if (a >= fire::AUTO_MAX_LEVEL) {
			m_autoTitle->setString(fmt::format("Auto Clicker  (Lv. {})", a).c_str());
			m_autoDesc->setString("MAX LEVEL");
			m_autoBtn->setString("MAX");
		} else {
			m_autoTitle->setString(fmt::format("Auto Clicker  (Lv. {})", a).c_str());
			m_autoDesc->setString(fmt::format("+{} click per second", fire::AUTO_GAIN).c_str());
			m_autoBtn->setString(fire::formatNumber(fire::autoCost(a)).c_str());
		}
	}

	void onBought() {
		FMODAudioEngine::sharedEngine()->playEffect("gold02.ogg");
		this->refresh();
	}

	void onNotEnough() {
		Notification::create("Not enough clicks!", NotificationIcon::Error)->show();
	}

	void onBuyTurbo(CCObject*) {
		int lvl = fire::getTurbo();
		if (lvl >= fire::TURBO_MAX_LEVEL) return;
		auto cost = fire::turboCost(lvl);
		if (fire::getCount() < cost) return this->onNotEnough();
		fire::setCount(fire::getCount() - cost);
		fire::setTurbo(lvl + 1);
		this->onBought();
	}

	void onBuyAuto(CCObject*) {
		int lvl = fire::getAuto();
		if (lvl >= fire::AUTO_MAX_LEVEL) return;
		auto cost = fire::autoCost(lvl);
		if (fire::getCount() < cost) return this->onNotEnough();
		fire::setCount(fire::getCount() - cost);
		fire::setAuto(lvl + 1);
		this->onBought();
	}

public:
	static ShopPopup* create() {
		auto ret = new ShopPopup();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

// =====================================================================
//  Main menu
// =====================================================================
class $modify(FireMenuLayer, MenuLayer) {
	struct Fields {
		CCLabelBMFont* m_counterLabel = nullptr;
	};

	// Position of a node, converted to this layer's coordinates.
	static CCPoint posInLayer(CCNode* layer, CCNode* node) {
		auto world = node->getParent()->convertToWorldSpace(node->getPosition());
		return layer->convertToNodeSpace(world);
	}

	bool init() {
		if (!MenuLayer::init()) return false;

		auto winSize = CCDirector::get()->getWinSize();

		// ---------------- Fire in the hole (above the daily chest) ----------------
		CCPoint pos = CCPoint{ winSize.width - 60.f, winSize.height - 120.f };

		CCNode* chest = nullptr;
		if (auto rightMenu = this->getChildByID("right-side-menu")) {
			chest = rightMenu->getChildByID("daily-chest-button");
		}
		if (!chest) chest = this->getChildByIDRecursive("daily-chest-button");

		if (chest && chest->getParent()) {
			auto local = posInLayer(this, chest);
			pos = CCPoint{ local.x, local.y + chest->getContentSize().height * 0.5f + 55.f };
		}

		pos.x = std::clamp(pos.x, 50.f, winSize.width - 75.f);
		pos.y = std::clamp(pos.y, 60.f, winSize.height - 75.f);

		// Big image button (resources/fire-in-the-hole.png), falls back to a text button.
		CCNode* btnSpr = CCSprite::create("fire-in-the-hole.png"_spr);
		if (btnSpr) {
			btnSpr->setScale(.50f);
		} else {
			auto fallback = ButtonSprite::create("Fire in the hole!", "bigFont.fnt", "GJ_button_06.png", .6f);
			fallback->setScale(.7f);
			btnSpr = fallback;
		}
		auto btn = CCMenuItemSpriteExtra::create(
			btnSpr, this, menu_selector(FireMenuLayer::onFireInTheHole)
		);
btn->setID("fire-in-the-hole-button"_spr);
auto menu = CCMenu::create();
menu->setID("fire-in-the-hole-menu"_spr);
menu->setPosition(pos);
menu->addChild(btn);
btn->setPosition(CCPoint{ 0.f, 0.f });
this->addChild(menu, 100);
// Counter above the image
auto label = CCLabelBMFont::create(fire::formatNumber(fire::getCount()).c_str(), "goldFont.fnt");
label->setScale(.8f);
label->setPosition(CCPoint{ pos.x, pos.y + btnSpr->getScaledContentSize().height * 0.5f + 12.f });
label->setID("fire-in-the-hole-counter"_spr);
this->addChild(label, 100);
m_fields->m_counterLabel = label;
// Passive income + counter refresh
this->addChild(FireTicker::create(label));
// ---------------- Shop button (above the player's account) ----------------
CCPoint shopPos = CCPoint{ 45.f, 150.f };
CCNode* nameNode = this->getChildByIDRecursive("player-username");
if (!nameNode) nameNode = this->getChildByIDRecursive("profile-button");
if (nameNode && nameNode->getParent()) {
auto local = posInLayer(this, nameNode);
shopPos = CCPoint{ local.x, local.y + 50.f };
}
shopPos.x = std::clamp(shopPos.x, 40.f, winSize.width - 75.f);
shopPos.y = std::clamp(shopPos.y, 40.f, winSize.height - 75.f);
CCNode* shopSpr = CCSprite::create("shop-button.png"_spr);
if (shopSpr) {
shopSpr->setScale(.45f);
} else {
auto fallback = ButtonSprite::create("Shop", "bigFont.fnt", "GJ_button_01.png", .6f);
fallback->setScale(.8f);
shopSpr = fallback;
}
auto shopBtn = CCMenuItemSpriteExtra::create(
shopSpr, this, menu_selector(FireMenuLayer::onOpenShop)
);
shopBtn->setID("shop-button"_spr);
auto shopMenu = CCMenu::create();
shopMenu->setID("shop-menu"_spr);
shopMenu->setPosition(shopPos);
shopMenu->addChild(shopBtn);
shopBtn->setPosition(CCPoint{ 0.f, 0.f });
this->addChild(shopMenu, 100);
return true;
}
	void onFireInTheHole(CCObject*) {
		fire::setCount(fire::getCount() + 1);

		if (m_fields->m_counterLabel) {
			auto label = m_fields->m_counterLabel;
			label->setString(fire::formatNumber(fire::getCount()).c_str());
			label->stopAllActions();
			label->setScale(.8f);
			label->runAction(CCSequence::create(
				CCScaleTo::create(.05f, 1.05f),
				CCScaleTo::create(.10f, .8f),
				nullptr
			));
		}

		if (Mod::get()->getSettingValue<bool>("play-sound")) {
			FMODAudioEngine::sharedEngine()->playEffect("explode_11.ogg");
		}
	}

	void onOpenShop(CCObject*) {
		if (auto popup = ShopPopup::create()) {
			// MenuLayer::init runs before the scene switch, so make sure it shows on this scene.
			popup->m_scene = this;
			popup->show();
		}
	}
};
