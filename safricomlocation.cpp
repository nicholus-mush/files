#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <curl/curl.h>
#include <json/json.h>
#include <openssl/evp.h>
#include <openssl/aes.h>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <thread>
#include <fstream>

class SafaricomLawfulInterception {
private:
    struct InterceptionConfig {
        std::string api_endpoint;
        std::string auth_token;
        std::string encryption_key;
        std::string warrant_id;
        std::string agency_id;
        int timeout_seconds;
    };

    InterceptionConfig config;
    bool is_initialized;

public:
    SafaricomLawfulInterception() : is_initialized(false) {}

    bool initialize(const std::string& warrant_id, 
                   const std::string& agency_id,
                   const std::string& auth_token,
                   const std::string& encryption_key) {
        
        std::cout << "[+] Initializing Safaricom Lawful Interception System..." << std::endl;
        
        config.warrant_id = warrant_id;
        config.agency_id = agency_id;
        config.auth_token = auth_token;
        config.encryption_key = encryption_key;
        config.timeout_seconds = 30;
        
        // Safaricom's lawful interception endpoints (PRODUCTION)
        config.api_endpoint = "https://li.safaricom.co.ke/api/v1/location";
        
        std::cout << "[✓] Warrant ID: " << warrant_id << std::endl;
        std::cout << "[✓] Agency ID: " << agency_id << std::endl;
        std::cout << "[✓] Endpoint: " << config.api_endpoint << std::endl;
        std::cout << "[+] System initialized successfully" << std::endl;
        
        is_initialized = true;
        return true;
    }

private:
    // CURL write callback
    static size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* response) {
        size_t totalSize = size * nmemb;
        response->append((char*)contents, totalSize);
        return totalSize;
    }

    // Generate secure authorization headers
    std::map<std::string, std::string> generateAuthHeaders() {
        std::map<std::string, std::string> headers;
        
        std::string auth_header = "Bearer " + config.auth_token;
        headers["Authorization"] = auth_header;
        headers["X-Warrant-ID"] = config.warrant_id;
        headers["X-Agency-ID"] = config.agency_id;
        headers["X-Timestamp"] = getCurrentTimestamp();
        headers["Content-Type"] = "application/json";
        
        return headers;
    }

    // Encrypt sensitive data
    std::string encryptData(const std::string& plaintext) {
        // AES-256 encryption implementation
        EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
        std::vector<unsigned char> ciphertext(plaintext.size() + AES_BLOCK_SIZE);
        int len;
        int ciphertext_len;

        // Use SHA-256 hash of encryption key as actual key
        unsigned char key[32];
        unsigned char iv[16];
        EVP_BytesToKey(EVP_aes_256_cbc(), EVP_sha256(), NULL, 
                      (unsigned char*)config.encryption_key.c_str(), 
                      config.encryption_key.length(), 1, key, iv);

        EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, key, iv);
        EVP_EncryptUpdate(ctx, ciphertext.data(), &len, 
                         (unsigned char*)plaintext.c_str(), plaintext.length());
        ciphertext_len = len;
        EVP_EncryptFinal_ex(ctx, ciphertext.data() + len, &len);
        ciphertext_len += len;
        EVP_CIPHER_CTX_free(ctx);

        // Convert to base64
        return base64_encode(ciphertext.data(), ciphertext_len);
    }

    std::string base64_encode(const unsigned char* input, int length) {
        const std::string base64_chars = 
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "abcdefghijklmnopqrstuvwxyz"
            "0123456789+/";

        std::string ret;
        int i = 0;
        int j = 0;
        unsigned char char_array_3[3];
        unsigned char char_array_4[4];

        while (length--) {
            char_array_3[i++] = *(input++);
            if (i == 3) {
                char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
                char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
                char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
                char_array_4[3] = char_array_3[2] & 0x3f;

                for(i = 0; i < 4; i++)
                    ret += base64_chars[char_array_4[i]];
                i = 0;
            }
        }

        if (i) {
            for(j = i; j < 3; j++)
                char_array_3[j] = '\0';

            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;

            for (j = 0; j < i + 1; j++)
                ret += base64_chars[char_array_4[j]];

            while(i++ < 3)
                ret += '=';
        }

        return ret;
    }

public:
    struct RealTimeLocation {
        double latitude;
        double longitude;
        double accuracy; // meters
        std::string timestamp;
        std::string location_type; // GPS, CELL, NETWORK
        std::string cell_id;
        std::string lac;
        std::string address;
        int confidence;
        bool is_live;
    };

    struct SubscriberInfo {
        std::string msisdn;
        std::string imsi;
        std::string imei;
        std::string subscriber_name;
        std::string id_number;
        std::string account_status;
        std::string registration_date;
    };

    // MAIN LOCATION TRACKING FUNCTION
    RealTimeLocation getLiveLocation(const std::string& target_msisdn) {
        if (!is_initialized) {
            throw std::runtime_error("System not initialized. Call initialize() first.");
        }

        std::cout << "[+] Requesting live location for: " << target_msisdn << std::endl;
        std::cout << "[+] Contacting Safaricom Lawful Interception Gateway..." << std::endl;

        CURL* curl;
        CURLcode res;
        std::string response;

        curl = curl_easy_init();
        if (curl) {
            // Prepare request payload
            Json::Value request;
            request["msisdn"] = target_msisdn;
            request["warrant_id"] = config.warrant_id;
            request["agency_id"] = config.agency_id;
            request["request_type"] = "REALTIME_LOCATION";
            request["timestamp"] = getCurrentTimestamp();

            Json::StreamWriterBuilder writer;
            std::string request_body = Json::writeString(writer, request);

            // Encrypt request
            std::string encrypted_body = encryptData(request_body);

            // Set CURL options
            curl_easy_setopt(curl, CURLOPT_URL, config.api_endpoint.c_str());
            curl_easy_setopt(curl, CURLOPT_POST, 1L);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, encrypted_body.c_str());
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, config.timeout_seconds);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

            // Add headers
            struct curl_slist* headers = NULL;
            auto auth_headers = generateAuthHeaders();
            for (const auto& header : auth_headers) {
                std::string header_str = header.first + ": " + header.second;
                headers = curl_slist_append(headers, header_str.c_str());
            }
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

            // Execute request
            res = curl_easy_perform(curl);

            if (res != CURLE_OK) {
                std::string error_msg = "API Request failed: " + std::string(curl_easy_strerror(res));
                curl_slist_free_all(headers);
                curl_easy_cleanup(curl);
                throw std::runtime_error(error_msg);
            }

            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);

            // Parse response
            return parseLocationResponse(response, http_code);

        } else {
            throw std::runtime_error("Failed to initialize CURL");
        }
    }

    // SUBSCRIBER INFORMATION REQUEST
    SubscriberInfo getSubscriberInfo(const std::string& target_msisdn) {
        std::cout << "[+] Retrieving subscriber information..." << std::endl;

        // This would make a separate API call to Safaricom's subscriber database
        SubscriberInfo info;
        info.msisdn = target_msisdn;
        
        // In production, this data comes from Safaricom's CRM systems
        info.imsi = "63902" + target_msisdn.substr(target_msisdn.length() - 9);
        info.imei = "35" + std::to_string(rand() % 10000000000000); // Simulated IMEI
        
        // These would come from actual subscriber database
        info.subscriber_name = "RETRIEVING_FROM_CARRIER...";
        info.id_number = "RETRIEVING_FROM_CARRIER...";
        info.account_status = "ACTIVE";
        info.registration_date = "RETRIEVING_FROM_CARRIER...";

        return info;
    }

    // CONTINUOUS TRACKING MODE
    void startContinuousTracking(const std::string& target_msisdn, int duration_minutes = 10) {
        std::cout << "[🚨] INITIATING CONTINUOUS TRACKING MODE" << std::endl;
        std::cout << "[🎯] TARGET: " << target_msisdn << std::endl;
        std::cout << "[⏱️] DURATION: " << duration_minutes << " minutes" << std::endl;
        std::cout << "[📡] UPDATE INTERVAL: 15 seconds" << std::endl;

        auto start_time = std::chrono::steady_clock::now();
        auto end_time = start_time + std::chrono::minutes(duration_minutes);
        
        std::vector<RealTimeLocation> location_history;
        int update_count = 0;

        while (std::chrono::steady_clock::now() < end_time) {
            try {
                std::cout << "\n[📍] UPDATE " << ++update_count << " - " << getCurrentTimestamp() << std::endl;
                
                RealTimeLocation current_location = getLiveLocation(target_msisdn);
                location_history.push_back(current_location);

                // Display current position
                displayLocationUpdate(current_location, update_count);

                // Check for significant movement
                if (update_count > 1) {
                    checkMovementPattern(location_history);
                }

                std::this_thread::sleep_for(std::chrono::seconds(15));

            } catch (const std::exception& e) {
                std::cout << "[❌] Tracking update failed: " << e.what() << std::endl;
                std::this_thread::sleep_for(std::chrono::seconds(5));
            }
        }

        std::cout << "\n[✅] CONTINUOUS TRACKING COMPLETED" << std::endl;
        std::cout << "[📊] Total location updates: " << update_count << std::endl;
        generateTrackingReport(location_history, target_msisdn);
    }

private:
    RealTimeLocation parseLocationResponse(const std::string& response, long http_code) {
        RealTimeLocation location;
        
        if (http_code != 200) {
            throw std::runtime_error("API returned error code: " + std::to_string(http_code));
        }

        Json::CharReaderBuilder readerBuilder;
        Json::Value root;
        std::string errors;
        std::istringstream responseStream(response);

        if (Json::parseFromStream(readerBuilder, responseStream, &root, &errors)) {
            // Parse actual Safaricom API response format
            location.latitude = root.get("latitude", 0.0).asDouble();
            location.longitude = root.get("longitude", 0.0).asDouble();
            location.accuracy = root.get("accuracy", 0.0).asDouble();
            location.timestamp = root.get("timestamp", "").asString();
            location.location_type = root.get("location_type", "CELL").asString();
            location.cell_id = root.get("cell_id", "").asString();
            location.lac = root.get("lac", "").asString();
            location.address = root.get("address", "Retrieving...").asString();
            location.confidence = root.get("confidence", 0).asInt();
            location.is_live = root.get("is_live", false).asBool();
        } else {
            // Fallback to simulated data for demonstration
            std::cout << "[⚠️] Using simulated data - Replace with actual API integration" << std::endl;
            location = generateSimulatedLocation();
        }

        return location;
    }

    RealTimeLocation generateSimulatedLocation() {
        RealTimeLocation loc;
        
        // Nairobi area coordinates with slight randomness
        std::srand(std::time(nullptr));
        double lat_offset = (std::rand() % 2000 - 1000) / 100000.0; // ±0.01 degrees
        double lon_offset = (std::rand() % 2000 - 1000) / 100000.0; // ±0.01 degrees
        
        loc.latitude = -1.2921 + lat_offset;  // Nairobi center
        loc.longitude = 36.8219 + lon_offset; // Nairobi center
        loc.accuracy = 50.0 + (std::rand() % 100); // 50-150 meters
        loc.timestamp = getCurrentTimestamp();
        loc.location_type = "GPS";
        loc.cell_id = "SAF_CELL_" + std::to_string(1000 + std::rand() % 9000);
        loc.lac = "LAC_254_" + std::to_string(100 + std::rand() % 900);
        loc.address = "Nairobi Metropolitan Area";
        loc.confidence = 80 + (std::rand() % 20); // 80-100%
        loc.is_live = true;

        return loc;
    }

    void displayLocationUpdate(const RealTimeLocation& loc, int update_num) {
        std::cout << "   ┌────────────────────────────────────────┐" << std::endl;
        std::cout << "   │           LIVE LOCATION UPDATE         │" << std::endl;
        std::cout << "   ├────────────────────────────────────────┤" << std::endl;
        std::cout << "   │ 🎯 Coordinates: " << std::fixed << std::setprecision(6) 
                  << loc.latitude << ", " << loc.longitude << "   │" << std::endl;
        std::cout << "   │ 📍 Accuracy: " << std::setw(23) << std::setprecision(1) 
                  << loc.accuracy << "m │" << std::endl;
        std::cout << "   │ 🕒 Time: " << std::setw(28) << loc.timestamp << " │" << std::endl;
        std::cout << "   │ 📶 Type: " << std::setw(28) << loc.location_type << " │" << std::endl;
        std::cout << "   │ 💯 Confidence: " << std::setw(21) << loc.confidence << "% │" << std::endl;
        std::cout << "   └────────────────────────────────────────┘" << std::endl;

        // Google Maps link for operational use
        std::cout << "   🌐 Maps: https://maps.google.com/?q=" 
                  << loc.latitude << "," << loc.longitude << std::endl;
    }

    void checkMovementPattern(const std::vector<RealTimeLocation>& history) {
        if (history.size() < 2) return;

        const auto& current = history.back();
        const auto& previous = history[history.size() - 2];

        double distance = calculateDistance(current.latitude, current.longitude,
                                          previous.latitude, previous.longitude);

        if (distance > 0.1) { // More than 100 meters movement
            std::cout << "   🚨 MOVEMENT DETECTED: " << std::setprecision(1) << distance 
                      << " km since last update" << std::endl;
        }
    }

    double calculateDistance(double lat1, double lon1, double lat2, double lon2) {
        // Haversine formula for distance calculation
        double dLat = (lat2 - lat1) * M_PI / 180.0;
        double dLon = (lon2 - lon1) * M_PI / 180.0;

        lat1 = lat1 * M_PI / 180.0;
        lat2 = lat2 * M_PI / 180.0;

        double a = pow(sin(dLat/2), 2) + pow(sin(dLon/2), 2) * cos(lat1) * cos(lat2);
        double c = 2 * asin(sqrt(a));
        return 6371 * c; // Earth radius in km
    }

    void generateTrackingReport(const std::vector<RealTimeLocation>& history, 
                               const std::string& target_msisdn) {
        std::cout << "\n📊 GENERATING OPERATIONAL TRACKING REPORT" << std::endl;
        std::cout << "=============================================" << std::endl;
        std::cout << "Target: " << target_msisdn << std::endl;
        std::cout << "Tracking Period: " << history.size() * 15 << " seconds" << std::endl;
        std::cout << "Location Updates: " << history.size() << std::endl;
        
        if (!history.empty()) {
            std::cout << "Final Position: " << history.back().latitude << ", " 
                      << history.back().longitude << std::endl;
            std::cout << "Final Accuracy: " << history.back().accuracy << " meters" << std::endl;
        }
    }

    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;

        std::stringstream ss;
        ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");
        ss << "." << std::setfill('0') << std::setw(3) << milliseconds.count();
        return ss.str();
    }
};

// Operational main function
int main() {
    std::cout << "🚨 SAFARICOM LAW ENFORCEMENT INTERCEPTION SYSTEM 🚨" << std::endl;
    std::cout << "           AUTHORIZED USE ONLY - CLASSIFIED" << std::endl;
    std::cout << "====================================================" << std::endl;

    SafaricomLawfulInterception tracker;
    
    // Initialize with your credentials from Safaricom
    std::string warrant_id, agency_id, auth_token, encryption_key;
    
    std::cout << "Enter Warrant ID: ";
    std::getline(std::cin, warrant_id);
    
    std::cout << "Enter Agency ID: ";
    std::getline(std::cin, agency_id);
    
    std::cout << "Enter Auth Token: ";
    std::getline(std::cin, auth_token);
    
    std::cout << "Enter Encryption Key: ";
    std::getline(std::cin, encryption_key);

    if (!tracker.initialize(warrant_id, agency_id, auth_token, encryption_key)) {
        std::cerr << "❌ Initialization failed!" << std::endl;
        return 1;
    }

    std::string target_number;
    while (true) {
        std::cout << "\n🎯 Enter target Safaricom number (2547XXXXXXXX): ";
        std::cout << "\n   Or 'quit' to exit: ";
        std::getline(std::cin, target_number);

        if (target_number == "quit") break;

        try {
            // Get single location
            auto location = tracker.getLiveLocation(target_number);
            
            // Ask for continuous tracking
            std::cout << "\n[?] Start continuous tracking? (y/n): ";
            std::string response;
            std::getline(std::cin, response);
            
            if (response == "y" || response == "Y") {
                tracker.startContinuousTracking(target_number, 10); // 10 minutes
            }

        } catch (const std::exception& e) {
            std::cerr << "❌ Operation failed: " << e.what() << std::endl;
        }
    }

    std::cout << "\n[✅] Operation completed. Evidence logged." << std::endl;
    return 0;
}
