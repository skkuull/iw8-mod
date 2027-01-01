#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdMarketplace.hpp"
#include "../structured_reply.hpp"

#include "game/game.hpp"

#include "utils/json.hpp"

namespace demonware
{
	bdMarketplace::bdMarketplace() : service(80, "bdMarketplace")
	{
		this->register_task(42, &bdMarketplace::startExchangeTransaction);
		this->register_task(43, &bdMarketplace::purchaseOnSteamInitialize);
		this->register_task(44, &bdMarketplace::purchaseOnSteamFinalize);
		this->register_task(49, &bdMarketplace::getExpiredInventoryItems);
		this->register_task(58, &bdMarketplace::validateInventoryItemsToken);
		this->register_task(60, &bdMarketplace::steamProcessDurable);
		this->register_task(85, &bdMarketplace::steamProcessDurableV2);
		this->register_task(106, &bdMarketplace::purchaseSkus);
		this->register_task(130, &bdMarketplace::getBalance);
		this->register_task(132, &bdMarketplace::getBalanceV2);
		this->register_task(165, &bdMarketplace::getInventoryPaginated);
		this->register_task(193, &bdMarketplace::putPlayersInventoryItems);
		this->register_task(199, &bdMarketplace::pawnItems);
		this->register_task(232, &bdMarketplace::getEntitlements);
		this->register_task(69, &bdMarketplace::getInventoryPage);
	}

	void bdMarketplace::getInventoryPage(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer);
		const auto context = request.string(1);
		if (context.empty() || context.size() > 16 || context.find('\0') != std::string::npos)
			throw std::runtime_error("Invalid inventory context");
		std::string owner, response;
		protobuf::number(owner, 1, server->user_id());
		protobuf::bytes(owner, 2, "uno");
		protobuf::bytes(response, 1, owner);
		protobuf::bytes(response, 2, context);
		protobuf::bytes(response, 3, "");
		// New local accounts have no granted inventory records. Repeated field4 is
		// absent and the final page token is empty; no items or entitlements are fabricated.
		send_structured_reply(server, this->task_id(), std::move(response));
	}

	void bdMarketplace::startExchangeTransaction(service_server* server, byte_buffer* buffer) const
	{
		class bdStartExchangeTransactionResult final : public bdTaskResult
		{
		public:
			std::string m_exchangeTransactionId;

			void serialize(byte_buffer* data) override
			{
				data->write_string(m_exchangeTransactionId);
			}
		};

		std::string platform;
		buffer->read_string(&platform);

		auto reply = server->create_reply(this->task_id());
		auto info = std::make_unique<bdStartExchangeTransactionResult>();
		info->m_exchangeTransactionId = std::to_string(service_reply::transaction_id);
		reply.add(info);
		reply.send();
	}

	void bdMarketplace::purchaseOnSteamInitialize(service_server* server, byte_buffer* buffer) const
	{
		/*class bdPurchaseInitializeResult final : public bdTaskResult
		{
		public:
			std::uint64_t m_orderId;

			void serialize(byte_buffer* data) override
			{
				data->write_uint64(m_orderId);
			}
		};

		std::string platform;
		std::string m_exchangeTransactionId;
		std::uint32_t skuId;
		std::string language;
		std::uint64_t userID;
		std::string contextUser;

		buffer->read_string(&platform);
		buffer->read_string(&m_exchangeTransactionId);
		buffer->read_uint32(&skuId);
		buffer->read_string(&language);
		buffer->read_uint64(&userID);
		buffer->read_string(&contextUser);

		auto reply = server->create_reply(this->task_id());
		auto info = std::make_unique<bdPurchaseInitializeResult>();
		info->m_orderId = 0; // would need to emulate steam microtransaction stuff...
		reply.add(info);
		reply.send();*/

		server->create_reply(this->task_id(), BD_MARKETPLACE_STEAM_NOT_APPROVED).send();
	}

	void bdMarketplace::purchaseOnSteamFinalize(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::getExpiredInventoryItems(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::validateInventoryItemsToken(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::steamProcessDurable(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::steamProcessDurableV2(service_server* server, byte_buffer* buffer) const
	{
		std::string platform;
		buffer->read_string(&platform);

		std::string unk1;
		buffer->read_string(&unk1);

		std::uint32_t unk2;
		buffer->read_uint32(&unk2);

		std::uint64_t unk3;
		buffer->read_uint64(&unk3);

		std::string unk4;
		buffer->read_string(&unk4);

		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::purchaseSkus(service_server* server, byte_buffer* buffer) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::getBalance(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::getBalanceV2(service_server* server, byte_buffer* buffer) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::getInventoryPaginated(service_server* server, byte_buffer* buffer) const
	{

		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::putPlayersInventoryItems(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::pawnItems(service_server* server, byte_buffer* buffer) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}

	void bdMarketplace::getEntitlements(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}
}
