#include "ddebug/debug.h"

#include "stdext/network.hpp"
#include "stdext/string.hpp"
#include <format>
#include <vector>

namespace Debug {
    constexpr auto kProtocolSignature = 0x44434D44;

    struct CommandHeader {
        int signature;
        int command;
        int length;
    };

    inline void createHeader(CommandHeader& header, int code, int length) {
        header.signature = ntohl(kProtocolSignature);
        header.command = ntohl(static_cast<int>(code));
        header.length = ntohl(length);
    }

    inline bool parseHeader(CommandHeader& header) {
        header.signature = ntohl(header.signature);
        header.command = ntohl(header.command);
        header.length = ntohl(header.length);

        return header.signature == kProtocolSignature && header.length >= 0;
    }

    TransportData::TransportData(const std::string& content) {
        update(content);
    }

    bool TransportData::contains(const std::string& key) const {
        return m_entries.contains(key);
    }

    void TransportData::insert(const std::string& key, const std::string& value) {
        m_entries.insert(key, value);
    }

    void TransportData::append(const std::string& key, const std::string& value) {
        if (m_entries.contains(key)) {
            m_entries[key] += std::format(";{}", value);
        } else {
            insert(key, value);
        }
    }

    void TransportData::remove(const std::string& key) {
        m_entries.remove(key);
    }

    void TransportData::clear() {
        m_entries.clear();
    }

    std::string TransportData::get_value(const std::string& key) const {
        return m_entries.at(key);
    }

    std::vector<std::string> TransportData::get_values(const std::string& key) const {
        return stdext::string::split(get_value(key), ';');
    }

    std::string TransportData::stringfy() const {
        auto buffer = std::vector<std::string>();

        for (const auto& [key, value] : m_entries) {
            buffer.push_back(std::format("{}={}", key, value));
        }

        return stdext::string::join(buffer, "\n");
    }

    bool TransportData::update(const std::string& content) {
        auto lines = stdext::string::split(content, "\n");

        m_entries.clear();

        for (const auto& line_content : lines) {
            auto separator_pos = line_content.find('=');

            if (separator_pos == std::string::npos) {
                return false;
            }

            auto key = line_content.substr(0, separator_pos);
            auto value = line_content.substr(separator_pos + 1);

            m_entries.insert(key, value);
        }

        return true;
    }

    TransportBase::~TransportBase() {
        if (m_client_fd >= 0) {
            stdext::network::close_socket(m_client_fd);
        }

        if (m_server_fd >= 0) {
            stdext::network::close_socket(m_server_fd);
        }

        if (m_socket_config != nullptr) {
            stdext::network::destroy_config(m_socket_config);
        }
    }

    bool TransportBase::isConnected() const {
        return stdext::network::is_connected(m_client_fd);
    }

    bool TransportBase::send(int code, const TransportData& data) const {
        auto header = CommandHeader();
        auto header_size = sizeof(header);

        auto content_data = data.stringfy();
        auto content_length = content_data.length();

        createHeader(header, code, content_length);

        if (stdext::network::send(m_client_fd, (char*)(&header), header_size) < static_cast<long>(header_size)) {
            return false;
        }

        if (stdext::network::send(m_client_fd, content_data.c_str(), content_length) < static_cast<long>(content_length)) {
            return false;
        }

        return true;
    }

    bool TransportBase::receive(int& code, TransportData& data) const {
        auto header = CommandHeader();
        auto header_size = sizeof(header);

        if (stdext::network::receive(m_client_fd, (char*)(&header), header_size) < static_cast<long>(header_size)) {
            return false;
        }

        if (!parseHeader(header)) {
            return false;
        }

        if (header.length > 0) {
            auto content = std::string(header.length, 0);
            auto received = stdext::network::receive(m_client_fd, content.data(), header.length);

            if (received < static_cast<long>(header.length)) {
                return false;
            }

            if (!data.update(content)) {
                return false;
            }
        }

        code = header.command;

        return true;
    }

    TransportClient::TransportClient(const std::string& host, int port) {
        m_socket_config = stdext::network::create_config(host, port);

        if (m_socket_config == nullptr) {
            throw TransportError("failed to create socket config.");
        }

        m_client_fd = stdext::network::open_socket(m_socket_config, SOCK_STREAM, 0);

        if (m_client_fd < 0) {
            throw TransportError("failed to open socket.");
        }

        if (!stdext::network::connect(m_socket_config, m_client_fd)) {
            throw TransportError("failed to connect to the server.");
        }
    }

    bool TransportClient::isConnected() const {
        return TransportBase::isConnected();
    }

    bool TransportClient::sendRequest(RequestCode code, const TransportData& data) {
        return TransportBase::send(static_cast<int>(code), data);
    }

    bool TransportClient::getResponse(ResponseCode& response_code, TransportData& response_data) {
        int output_code;

        if (!TransportBase::receive(output_code, response_data)) {
            return false;
        }

        response_code = static_cast<ResponseCode>(output_code);
        return true;
    }

    TransportServer::TransportServer(const std::string& host, int port) {
        m_socket_config = stdext::network::create_config(host, port);

        if (m_socket_config == nullptr) {
            throw TransportError("failed to create socket config.");
        }

        m_server_fd = stdext::network::open_socket(m_socket_config, SOCK_STREAM, 0);

        if (m_server_fd < 0) {
            throw TransportError("failed to open socket.");
        }

        if (!stdext::network::bind(m_socket_config, m_server_fd)) {
            throw TransportError("failed to bind socket.");
        }

        if (!stdext::network::listen(m_server_fd, 3)) {
            throw TransportError("failed to create listener.");
        }
    }

    bool TransportServer::isConnected() const {
        return TransportBase::isConnected();
    }

    bool TransportServer::acceptConnection() {
        m_client_fd = stdext::network::accept(m_socket_config, m_server_fd);
        return m_client_fd >= 0;
    }

    bool TransportServer::getRequest(RequestCode& request_code, TransportData& request_data) const {
        int output_code;

        if (!TransportBase::receive(output_code, request_data)) {
            return false;
        }

        request_code = static_cast<RequestCode>(output_code);
        return true;
    }

    bool TransportServer::sendResponse(ResponseCode code, const TransportData& data) const {
        return TransportBase::send(static_cast<int>(code), data);
    }

    bool TransportServer::sendResponse(ResponseCode code, const std::string& message) const {
        auto response = TransportData();

        response.insert("message", message);

        return TransportBase::send(static_cast<int>(code), response);
    }
}
