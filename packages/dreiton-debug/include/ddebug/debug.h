// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "stdext/network.hpp"
#include "stdext/hash_map.hpp"

#include <stdexcept>
#include <string>

namespace Debug {
    enum class ResponseCode {
        Fatal,
        Error,
        Warn,
        Success
    };

    enum class RequestCode {
        Status,
        Trace,
        Locals,
        Bytecode,
        Execute,
        Continue,
        Step,
        Stop,
        Break,
        List,
        Clear,
        Close
    };

    struct TransportError : public std::runtime_error {
        explicit TransportError(const std::string& message)
            : std::runtime_error(message) {}
    };

    class TransportData {
    public:
        friend class TransportBase;

        TransportData() = default;
        TransportData(const std::string& content);

        bool contains(const std::string& key) const;

        void insert(const std::string& key, const std::string& value);
        void append(const std::string& key, const std::string& value);
        void remove(const std::string& key);
        void clear();

        std::string get_value(const std::string& key) const;
        std::vector<std::string> get_values(const std::string& key) const;

    private:
        stdext::hash_map<std::string, std::string> m_entries;

        std::string stringfy() const;

        bool update(const std::string& content);
    };

    class TransportBase {
    protected:
        stdext::network::socket_config* m_socket_config = nullptr;

        int m_server_fd = -1;
        int m_client_fd = -1;

        ~TransportBase();

        bool isConnected() const;

        bool send(int code, const TransportData& data) const;

        bool receive(int& code, TransportData& data) const;
    };

    class TransportClient : TransportBase {
    public:
        TransportClient(const std::string& host, int port);

        bool isConnected() const;

        bool sendRequest(RequestCode request_code, const TransportData& data = TransportData());

        bool getResponse(ResponseCode& response_code, TransportData& data);
    };

    class TransportServer : TransportBase {
    public:
        TransportServer(const std::string& host, int port);

        bool isConnected() const;

        bool acceptConnection();

        bool getRequest(RequestCode& request_code, TransportData& data) const;

        bool sendResponse(ResponseCode response_code, const TransportData& data = TransportData()) const;

        bool sendResponse(ResponseCode code, const std::string& message) const;
    };
}
