#include "../Sorting.h"
#include "../Visualizer/visualizer.h"
#include "json_util.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
    using SortFunction = void (*)(std::vector<int>&, Sorting::Visualizer*);

    struct AlgorithmMeta
    {
        std::string id;
        std::string shortcut;
        std::string name;
        std::string category;
        std::string best;
        std::string average;
        std::string worst;
        std::string space;
        bool stable;
        std::string description;
        SortFunction fn;
    };

    const std::vector<AlgorithmMeta>& getAlgorithms()
    {
        static const std::vector<AlgorithmMeta> algorithms = {
            {
                "insertion", "1", "Insertion Sort", "Quadratic",
                "O(n)", "O(n^2)", "O(n^2)", "O(1)", true,
                "Builds the sorted prefix one element at a time by shifting larger items right. Very fast on nearly sorted inputs.",
                Sorting::insertion_sort
            },
            {
                "selection", "2", "Selection Sort", "Quadratic",
                "O(n^2)", "O(n^2)", "O(n^2)", "O(1)", false,
                "Repeatedly scans the unsorted suffix to find the minimum element and swaps it into place.",
                Sorting::selection_sort
            },
            {
                "bubble", "3", "Bubble Sort", "Quadratic",
                "O(n^2)", "O(n^2)", "O(n^2)", "O(1)", true,
                "Repeatedly steps through adjacent elements and swaps out-of-order pairs so larger values bubble to the end.",
                Sorting::bubble_sort
            },
            {
                "merge", "4", "Merge Sort", "Divide & Conquer",
                "O(n log n)", "O(n log n)", "O(n log n)", "O(n)", true,
                "Recursively splits the array in half and merges sorted halves in linear time with guaranteed O(n log n) performance.",
                Sorting::merge_sort
            },
            {
                "quick", "5", "Quick Sort", "Divide & Conquer",
                "O(n log n)", "O(n log n)", "O(n^2)", "O(log n)", false,
                "Lomuto-partition divide-and-conquer sort using the final element as pivot to partition smaller and larger items.",
                Sorting::quick_sort
            },
            {
                "shell", "6", "Shell Sort", "Gap-based",
                "O(n log n)", "O(n^1.5)", "O(n^2)", "O(1)", false,
                "Generalizes insertion sort by comparing and shifting elements across shrinking halving gaps.",
                Sorting::shell_sort
            },
            {
                "heap", "7", "Heap Sort", "Heap",
                "O(n log n)", "O(n log n)", "O(n log n)", "O(1)", false,
                "Constructs an in-place max-heap and repeatedly extracts the maximum element to the end of the array.",
                Sorting::heap_sort
            },
            {
                "counting", "8", "Counting Sort", "Non-comparison",
                "O(n + k)", "O(n + k)", "O(n + k)", "O(k)", true,
                "Counts integer frequencies across the value range (including negatives) and reconstructs the sorted array without comparisons.",
                Sorting::counting_sort
            },
            {
                "cocktail", "9", "Cocktail Sort", "Quadratic",
                "O(n)", "O(n^2)", "O(n^2)", "O(1)", true,
                "Bidirectional bubble sort that sweeps left-to-right and right-to-left to move both extremes quickly.",
                Sorting::cocktail_sort
            },
            {
                "comb", "0", "Comb Sort", "Gap-based",
                "O(n log n)", "O(n^2 / 2^p)", "O(n^2)", "O(1)", false,
                "Improves on bubble sort by comparing elements separated by a gap shrunk by 1.3 each pass to eliminate turtles.",
                Sorting::comb_sort
            }
        };
        return algorithms;
    }

    const AlgorithmMeta* findAlgorithm(const std::string& id)
    {
        for (const auto& algo : getAlgorithms())
        {
            if (algo.id == id)
            {
                return &algo;
            }
        }
        return nullptr;
    }

    constexpr std::size_t kMaxArraySize = 2000;
    constexpr std::size_t kDefaultMaxSteps = 200000;
    constexpr std::size_t kHardMaxSteps = 300000;
    constexpr int kMinAllowedValue = -100000;
    constexpr int kMaxAllowedValue = 100000;
    constexpr std::size_t kMaxRequestBytes = 2 * 1024 * 1024; // 2 MiB

    std::atomic<bool> gRunning{true};
    int gServerFd = -1;

    void handleSignal(int)
    {
        gRunning.store(false);
        if (gServerFd >= 0)
        {
            ::shutdown(gServerFd, SHUT_RDWR);
        }
    }

    std::string formatDouble(const double val, const int precision = 2)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision) << val;
        return oss.str();
    }

    void appendIntArray(std::string& out, const std::vector<int>& arr)
    {
        out.push_back('[');
        for (std::size_t i = 0; i < arr.size(); ++i)
        {
            if (i > 0) out.push_back(',');
            out += std::to_string(arr[i]);
        }
        out.push_back(']');
    }

    bool extractIntArray(
        const WebJson::Value& arrVal,
        std::vector<int>& out,
        std::string& error,
        const bool allowEmpty)
    {
        if (!arrVal.isArray())
        {
            error = "'array' must be a JSON array of integers";
            return false;
        }
        if (!allowEmpty && arrVal.arrVal.empty())
        {
            error = "'array' must not be empty";
            return false;
        }
        if (arrVal.arrVal.size() > kMaxArraySize)
        {
            error = "Array exceeds maximum length of " + std::to_string(kMaxArraySize);
            return false;
        }

        out.clear();
        out.reserve(arrVal.arrVal.size());
        for (const auto& item : arrVal.arrVal)
        {
            if (!item.isInt())
            {
                error = "All elements in 'array' must be integers";
                return false;
            }
            if (item.intVal < kMinAllowedValue || item.intVal > kMaxAllowedValue)
            {
                error = "Array values must be between " + std::to_string(kMinAllowedValue) +
                        " and " + std::to_string(kMaxAllowedValue);
                return false;
            }
            out.push_back(static_cast<int>(item.intVal));
        }
        return true;
    }

    double measureNativeTimeUs(const SortFunction fn, const std::vector<int>& input, std::vector<int>& sortedOut)
    {
        sortedOut = input;
        const auto t0 = std::chrono::steady_clock::now();
        fn(sortedOut, nullptr);
        const auto t1 = std::chrono::steady_clock::now();
        const double firstUs = std::chrono::duration<double, std::micro>(t1 - t0).count();

        // For fast runs on moderately sized arrays, average across multiple runs for stable microsecond readings.
        if (firstUs < 500.0 && input.size() <= 500)
        {
            constexpr int extraRuns = 9;
            std::vector<int> scratch;
            double totalUs = firstUs;
            for (int r = 0; r < extraRuns; ++r)
            {
                scratch = input;
                const auto s0 = std::chrono::steady_clock::now();
                fn(scratch, nullptr);
                const auto s1 = std::chrono::steady_clock::now();
                totalUs += std::chrono::duration<double, std::micro>(s1 - s0).count();
            }
            return totalUs / static_cast<double>(extraRuns + 1);
        }
        return firstUs;
    }

    struct HttpRequest
    {
        std::string method;
        std::string path;
        std::string body;
    };

    struct HttpResponse
    {
        int status = 200;
        std::string statusText = "OK";
        std::string contentType = "application/json; charset=utf-8";
        std::string body;
    };

    HttpResponse makeJsonError(const int status, const std::string& statusText, const std::string& message)
    {
        return HttpResponse{
            status,
            statusText,
            "application/json; charset=utf-8",
            "{\"error\":" + WebJson::quote(message) + "}"
        };
    }

    HttpResponse handleGetAlgorithms()
    {
        std::string json;
        json.reserve(4096);
        json += "{\"backend\":\"C++17 Native\",\"status\":\"ok\",\"algorithms\":[";
        const auto& algos = getAlgorithms();
        for (std::size_t i = 0; i < algos.size(); ++i)
        {
            const auto& a = algos[i];
            if (i > 0) json.push_back(',');
            json += "{";
            json += "\"id\":" + WebJson::quote(a.id) + ",";
            json += "\"shortcut\":" + WebJson::quote(a.shortcut) + ",";
            json += "\"name\":" + WebJson::quote(a.name) + ",";
            json += "\"category\":" + WebJson::quote(a.category) + ",";
            json += "\"best\":" + WebJson::quote(a.best) + ",";
            json += "\"average\":" + WebJson::quote(a.average) + ",";
            json += "\"worst\":" + WebJson::quote(a.worst) + ",";
            json += "\"space\":" + WebJson::quote(a.space) + ",";
            json += "\"stable\":" + std::string(a.stable ? "true" : "false") + ",";
            json += "\"description\":" + WebJson::quote(a.description);
            json += "}";
        }
        json += "]}";
        return HttpResponse{200, "OK", "application/json; charset=utf-8", std::move(json)};
    }

    HttpResponse handlePostSort(const std::string& body)
    {
        WebJson::Value root;
        std::string parseErr;
        if (!WebJson::parse(body, root, parseErr) || !root.isObject())
        {
            return makeJsonError(400, "Bad Request", parseErr.empty() ? "Expected JSON object body" : parseErr);
        }

        const auto* algoVal = root.find("algorithm");
        if (!algoVal || !algoVal->isString())
        {
            return makeJsonError(400, "Bad Request", "Missing string field 'algorithm'");
        }
        const AlgorithmMeta* algo = findAlgorithm(algoVal->strVal);
        if (!algo)
        {
            return makeJsonError(400, "Bad Request", "Unknown algorithm: " + algoVal->strVal);
        }

        const auto* arrVal = root.find("array");
        if (!arrVal)
        {
            return makeJsonError(400, "Bad Request", "Missing field 'array'");
        }

        std::vector<int> input;
        std::string arrErr;
        if (!extractIntArray(*arrVal, input, arrErr, true))
        {
            return makeJsonError(400, "Bad Request", arrErr);
        }

        std::size_t maxSteps = kDefaultMaxSteps;
        if (const auto* maxStepsVal = root.find("maxSteps"))
        {
            if (maxStepsVal->isInt() && maxStepsVal->intVal >= 0)
            {
                maxSteps = std::min<std::size_t>(static_cast<std::size_t>(maxStepsVal->intVal), kHardMaxSteps);
            }
        }

        std::vector<int> expected = input;
        std::sort(expected.begin(), expected.end());

        std::vector<int> nativeSorted;
        const double nativeTimeUs = measureNativeTimeUs(algo->fn, input, nativeSorted);

        std::vector<int> tracedArr = input;
        Sorting::Visualizer recorder(input, maxSteps);
        algo->fn(tracedArr, &recorder);

        const bool verified = (tracedArr == expected) && (nativeSorted == expected);

        const auto& steps = recorder.getSteps();
        std::string json;
        json.reserve(512 + input.size() * 14 + steps.size() * 24);

        json += "{";
        json += "\"algorithm\":" + WebJson::quote(algo->id) + ",";
        json += "\"name\":" + WebJson::quote(algo->name) + ",";
        json += "\"verified\":" + std::string(verified ? "true" : "false") + ",";
        json += "\"initial\":";
        appendIntArray(json, input);
        json += ",\"sorted\":";
        appendIntArray(json, tracedArr);
        json += ",\"stats\":{";
        json += "\"comparisons\":" + std::to_string(recorder.getComparisonCount()) + ",";
        json += "\"swaps\":" + std::to_string(recorder.getSwapCount()) + ",";
        json += "\"writes\":" + std::to_string(recorder.getWriteCount()) + ",";
        json += "\"totalSteps\":" + std::to_string(recorder.getTotalStepCount()) + ",";
        json += "\"recordedSteps\":" + std::to_string(steps.size()) + ",";
        json += "\"truncated\":" + std::string(recorder.isTruncated() ? "true" : "false") + ",";
        json += "\"nativeTimeUs\":" + formatDouble(nativeTimeUs, 2);
        json += "},\"steps\":[";

        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            if (i > 0) json.push_back(',');
            const auto& st = steps[i];
            json.push_back('[');
            json += std::to_string(static_cast<int>(st.op));
            json.push_back(',');
            json += std::to_string(st.a);
            json.push_back(',');
            json += std::to_string(st.b);
            for (const auto& [idx, val] : st.patches)
            {
                json.push_back(',');
                json += std::to_string(idx);
                json.push_back(',');
                json += std::to_string(val);
            }
            json.push_back(']');
        }

        json += "]}";
        return HttpResponse{200, "OK", "application/json; charset=utf-8", std::move(json)};
    }

    HttpResponse handlePostBenchmark(const std::string& body)
    {
        WebJson::Value root;
        std::string parseErr;
        if (!WebJson::parse(body, root, parseErr) || !root.isObject())
        {
            return makeJsonError(400, "Bad Request", parseErr.empty() ? "Expected JSON object body" : parseErr);
        }

        const auto* arrVal = root.find("array");
        if (!arrVal)
        {
            return makeJsonError(400, "Bad Request", "Missing field 'array'");
        }

        std::vector<int> input;
        std::string arrErr;
        if (!extractIntArray(*arrVal, input, arrErr, true))
        {
            return makeJsonError(400, "Bad Request", arrErr);
        }

        std::vector<const AlgorithmMeta*> targets;
        if (const auto* listVal = root.find("algorithms"))
        {
            if (!listVal->isArray())
            {
                return makeJsonError(400, "Bad Request", "'algorithms' must be an array of algorithm IDs");
            }
            for (const auto& item : listVal->arrVal)
            {
                if (!item.isString())
                {
                    return makeJsonError(400, "Bad Request", "Algorithm IDs must be strings");
                }
                const auto* meta = findAlgorithm(item.strVal);
                if (!meta)
                {
                    return makeJsonError(400, "Bad Request", "Unknown algorithm: " + item.strVal);
                }
                targets.push_back(meta);
            }
        }
        else
        {
            for (const auto& meta : getAlgorithms())
            {
                targets.push_back(&meta);
            }
        }

        std::vector<int> expected = input;
        std::sort(expected.begin(), expected.end());

        std::string json;
        json.reserve(2048);
        json += "{\"size\":" + std::to_string(input.size()) + ",\"results\":[";

        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            if (i > 0) json.push_back(',');
            const AlgorithmMeta* algo = targets[i];

            std::vector<int> nativeSorted;
            const double nativeTimeUs = measureNativeTimeUs(algo->fn, input, nativeSorted);

            // Count exact operations without storing step frames.
            std::vector<int> counted = input;
            Sorting::Visualizer counter(input, 0);
            algo->fn(counted, &counter);

            const bool verified = (nativeSorted == expected) && (counted == expected);

            json += "{";
            json += "\"id\":" + WebJson::quote(algo->id) + ",";
            json += "\"name\":" + WebJson::quote(algo->name) + ",";
            json += "\"category\":" + WebJson::quote(algo->category) + ",";
            json += "\"average\":" + WebJson::quote(algo->average) + ",";
            json += "\"verified\":" + std::string(verified ? "true" : "false") + ",";
            json += "\"comparisons\":" + std::to_string(counter.getComparisonCount()) + ",";
            json += "\"swaps\":" + std::to_string(counter.getSwapCount()) + ",";
            json += "\"writes\":" + std::to_string(counter.getWriteCount()) + ",";
            json += "\"totalSteps\":" + std::to_string(counter.getTotalStepCount()) + ",";
            json += "\"nativeTimeUs\":" + formatDouble(nativeTimeUs, 2);
            json += "}";
        }

        json += "]}";
        return HttpResponse{200, "OK", "application/json; charset=utf-8", std::move(json)};
    }

    HttpResponse handlePostTest(const std::string& body)
    {
        struct TestCase
        {
            std::string name;
            std::vector<int> data;
        };

        std::vector<TestCase> cases = {
            {"Empty", {}},
            {"Single", {42}},
            {"Duplicates & Negatives", {5, 1, 5, -3, 0, 12, -3, 8}},
            {"Already Sorted", {1, 2, 3, 4, 5, 6}},
            {"Reverse Sorted", {6, 5, 4, 3, 2, 1}},
            {"All Equal", {7, 7, 7, 7, 7}},
        };

        // Match tests/sorting_tests.cpp seeded random case.
        std::mt19937 engine(12345);
        std::uniform_int_distribution<int> dist(-100, 100);
        std::vector<int> seededRandom(100);
        for (int& v : seededRandom)
        {
            v = dist(engine);
        }
        cases.push_back({"Seeded Random (100)", std::move(seededRandom)});

        if (!body.empty())
        {
            WebJson::Value root;
            std::string parseErr;
            if (!WebJson::parse(body, root, parseErr) || !root.isObject())
            {
                return makeJsonError(400, "Bad Request", parseErr.empty() ? "Expected JSON object body" : parseErr);
            }
            if (const auto* customVal = root.find("customArray"))
            {
                if (!customVal->isNull())
                {
                    std::vector<int> customData;
                    std::string arrErr;
                    if (!extractIntArray(*customVal, customData, arrErr, true))
                    {
                        return makeJsonError(400, "Bad Request", arrErr);
                    }
                    cases.push_back({"Custom (" + std::to_string(customData.size()) + ")", std::move(customData)});
                }
            }
        }

        std::vector<std::vector<int>> expectedOutputs;
        expectedOutputs.reserve(cases.size());
        for (const auto& tc : cases)
        {
            std::vector<int> exp = tc.data;
            std::sort(exp.begin(), exp.end());
            expectedOutputs.push_back(std::move(exp));
        }

        const auto& algos = getAlgorithms();
        std::size_t passedChecks = 0;
        const std::size_t totalChecks = algos.size() * cases.size();
        double totalTimeUs = 0.0;

        std::string resultsJson;
        resultsJson.reserve(8192);
        resultsJson += "[";

        for (std::size_t aIdx = 0; aIdx < algos.size(); ++aIdx)
        {
            if (aIdx > 0) resultsJson.push_back(',');
            const auto& algo = algos[aIdx];
            std::size_t algoPassed = 0;
            double algoTimeUs = 0.0;

            std::string caseResults;
            caseResults += "[";
            for (std::size_t cIdx = 0; cIdx < cases.size(); ++cIdx)
            {
                if (cIdx > 0) caseResults.push_back(',');
                std::vector<int> actual;
                const double us = measureNativeTimeUs(algo.fn, cases[cIdx].data, actual);
                const bool ok = (actual == expectedOutputs[cIdx]);
                if (ok)
                {
                    ++algoPassed;
                    ++passedChecks;
                }
                algoTimeUs += us;
                totalTimeUs += us;

                caseResults += "{";
                caseResults += "\"caseName\":" + WebJson::quote(cases[cIdx].name) + ",";
                caseResults += "\"size\":" + std::to_string(cases[cIdx].data.size()) + ",";
                caseResults += "\"passed\":" + std::string(ok ? "true" : "false") + ",";
                caseResults += "\"timeUs\":" + formatDouble(us, 2);
                caseResults += "}";
            }
            caseResults += "]";

            resultsJson += "{";
            resultsJson += "\"id\":" + WebJson::quote(algo.id) + ",";
            resultsJson += "\"name\":" + WebJson::quote(algo.name) + ",";
            resultsJson += "\"passed\":" + std::to_string(algoPassed) + ",";
            resultsJson += "\"total\":" + std::to_string(cases.size()) + ",";
            resultsJson += "\"allPassed\":" + std::string(algoPassed == cases.size() ? "true" : "false") + ",";
            resultsJson += "\"totalTimeUs\":" + formatDouble(algoTimeUs, 2) + ",";
            resultsJson += "\"cases\":" + caseResults;
            resultsJson += "}";
        }
        resultsJson += "]";

        std::string caseNamesJson = "[";
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            if (i > 0) caseNamesJson.push_back(',');
            caseNamesJson += WebJson::quote(cases[i].name);
        }
        caseNamesJson += "]";

        std::string json;
        json.reserve(resultsJson.size() + 512);
        json += "{";
        json += "\"passed\":" + std::to_string(passedChecks) + ",";
        json += "\"total\":" + std::to_string(totalChecks) + ",";
        json += "\"allPassed\":" + std::string(passedChecks == totalChecks ? "true" : "false") + ",";
        json += "\"totalTimeUs\":" + formatDouble(totalTimeUs, 2) + ",";
        json += "\"caseNames\":" + caseNamesJson + ",";
        json += "\"algorithms\":" + resultsJson;
        json += "}";

        return HttpResponse{200, "OK", "application/json; charset=utf-8", std::move(json)};
    }

    std::string mimeTypeForPath(const std::filesystem::path& p)
    {
        const std::string ext = p.extension().string();
        if (ext == ".html") return "text/html; charset=utf-8";
        if (ext == ".css") return "text/css; charset=utf-8";
        if (ext == ".js") return "application/javascript; charset=utf-8";
        if (ext == ".json") return "application/json; charset=utf-8";
        if (ext == ".svg") return "image/svg+xml";
        if (ext == ".png") return "image/png";
        if (ext == ".ico") return "image/x-icon";
        return "application/octet-stream";
    }

    HttpResponse handleStaticFile(const std::filesystem::path& webRoot, const std::string& rawPath)
    {
        std::string rel = rawPath;
        const auto queryPos = rel.find('?');
        if (queryPos != std::string::npos)
        {
            rel = rel.substr(0, queryPos);
        }
        if (rel.empty() || rel == "/")
        {
            rel = "/index.html";
        }

        // Prevent path traversal.
        if (rel.find("..") != std::string::npos || rel.find('\\') != std::string::npos)
        {
            return makeJsonError(403, "Forbidden", "Invalid path");
        }
        if (!rel.empty() && rel[0] == '/')
        {
            rel.erase(0, 1);
        }

        const std::filesystem::path candidate = webRoot / rel;
        std::error_code ec;
        if (!std::filesystem::exists(candidate, ec) || !std::filesystem::is_regular_file(candidate, ec))
        {
            return makeJsonError(404, "Not Found", "Resource not found");
        }

        // Verify resolved canonical path stays within webRoot.
        const auto canonicalRoot = std::filesystem::weakly_canonical(webRoot, ec);
        const auto canonicalFile = std::filesystem::weakly_canonical(candidate, ec);
        if (ec)
        {
            return makeJsonError(404, "Not Found", "Resource not found");
        }
        const std::string rootStr = canonicalRoot.string();
        const std::string fileStr = canonicalFile.string();
        const bool withinRoot =
            fileStr.compare(0, rootStr.size(), rootStr) == 0 &&
            (fileStr.size() == rootStr.size() ||
             (!rootStr.empty() && rootStr.back() == '/') ||
             fileStr[rootStr.size()] == '/');
        if (!withinRoot)
        {
            return makeJsonError(403, "Forbidden", "Access denied");
        }

        std::ifstream file(canonicalFile, std::ios::binary);
        if (!file)
        {
            return makeJsonError(500, "Internal Server Error", "Failed to read file");
        }
        std::ostringstream buffer;
        buffer << file.rdbuf();
        return HttpResponse{200, "OK", mimeTypeForPath(canonicalFile), buffer.str()};
    }

    bool sendAll(const int fd, const char* data, std::size_t length)
    {
        std::size_t sent = 0;
        while (sent < length)
        {
            const ssize_t n = ::send(fd, data + sent, length - sent, 0);
            if (n <= 0)
            {
                return false;
            }
            sent += static_cast<std::size_t>(n);
        }
        return true;
    }

    bool readHttpRequest(const int clientFd, HttpRequest& req, int& errorStatus, std::string& errorText)
    {
        std::string raw;
        raw.reserve(4096);
        char chunk[4096];
        std::size_t headerEnd = std::string::npos;

        while (headerEnd == std::string::npos)
        {
            const ssize_t n = ::recv(clientFd, chunk, sizeof(chunk), 0);
            if (n <= 0)
            {
                return false;
            }
            raw.append(chunk, static_cast<std::size_t>(n));
            if (raw.size() > 65536 && raw.find("\r\n\r\n") == std::string::npos)
            {
                errorStatus = 431;
                errorText = "Request Header Fields Too Large";
                return false;
            }
            headerEnd = raw.find("\r\n\r\n");
        }

        const std::string headerBlock = raw.substr(0, headerEnd);
        const std::size_t bodyStart = headerEnd + 4;

        std::istringstream headerStream(headerBlock);
        std::string requestLine;
        if (!std::getline(headerStream, requestLine))
        {
            errorStatus = 400;
            errorText = "Bad Request";
            return false;
        }
        if (!requestLine.empty() && requestLine.back() == '\r')
        {
            requestLine.pop_back();
        }

        std::istringstream reqLineStream(requestLine);
        std::string httpVersion;
        if (!(reqLineStream >> req.method >> req.path >> httpVersion))
        {
            errorStatus = 400;
            errorText = "Bad Request";
            return false;
        }

        std::size_t contentLength = 0;
        std::string line;
        while (std::getline(headerStream, line))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            const auto colon = line.find(':');
            if (colon == std::string::npos) continue;

            std::string name = line.substr(0, colon);
            for (char& ch : name)
            {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
            if (name == "content-length")
            {
                std::string val = line.substr(colon + 1);
                const auto first = val.find_first_not_of(" \t");
                if (first != std::string::npos)
                {
                    val = val.substr(first);
                }
                try
                {
                    const auto parsed = std::stoull(val);
                    if (parsed > kMaxRequestBytes)
                    {
                        errorStatus = 413;
                        errorText = "Payload Too Large";
                        return false;
                    }
                    contentLength = static_cast<std::size_t>(parsed);
                }
                catch (...)
                {
                    errorStatus = 400;
                    errorText = "Bad Request";
                    return false;
                }
            }
        }

        req.body = raw.substr(bodyStart);
        while (req.body.size() < contentLength)
        {
            const std::size_t remaining = contentLength - req.body.size();
            const std::size_t toRead = std::min(sizeof(chunk), remaining);
            const ssize_t n = ::recv(clientFd, chunk, toRead, 0);
            if (n <= 0)
            {
                errorStatus = 400;
                errorText = "Bad Request";
                return false;
            }
            req.body.append(chunk, static_cast<std::size_t>(n));
        }
        if (req.body.size() > contentLength)
        {
            req.body.resize(contentLength);
        }
        return true;
    }

    void handleClient(const int clientFd, const std::filesystem::path webRoot)
    {
        timeval timeout{};
        timeout.tv_sec = 10;
        timeout.tv_usec = 0;
        ::setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        ::setsockopt(clientFd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

        HttpRequest req;
        int parseErrStatus = 0;
        std::string parseErrText;
        HttpResponse res;

        if (!readHttpRequest(clientFd, req, parseErrStatus, parseErrText))
        {
            if (parseErrStatus != 0)
            {
                res = makeJsonError(parseErrStatus, parseErrText, parseErrText);
            }
            else
            {
                ::close(clientFd);
                return;
            }
        }
        else
        {
            std::string cleanPath = req.path;
            const auto qpos = cleanPath.find('?');
            if (qpos != std::string::npos)
            {
                cleanPath = cleanPath.substr(0, qpos);
            }

            if (req.method == "OPTIONS")
            {
                res = HttpResponse{204, "No Content", "text/plain", ""};
            }
            else if (req.method == "GET" && (cleanPath == "/api/algorithms" || cleanPath == "/api/health"))
            {
                res = handleGetAlgorithms();
            }
            else if (req.method == "POST" && cleanPath == "/api/sort")
            {
                res = handlePostSort(req.body);
            }
            else if (req.method == "POST" && cleanPath == "/api/benchmark")
            {
                res = handlePostBenchmark(req.body);
            }
            else if (req.method == "POST" && cleanPath == "/api/test")
            {
                res = handlePostTest(req.body);
            }
            else if (req.method == "GET")
            {
                res = handleStaticFile(webRoot, req.path);
            }
            else
            {
                res = makeJsonError(405, "Method Not Allowed", "Unsupported HTTP method");
            }
        }

        std::ostringstream header;
        header << "HTTP/1.1 " << res.status << ' ' << res.statusText << "\r\n";
        header << "Content-Type: " << res.contentType << "\r\n";
        header << "Content-Length: " << res.body.size() << "\r\n";
        header << "Cache-Control: no-store\r\n";
        header << "Connection: close\r\n\r\n";

        const std::string headerStr = header.str();
        sendAll(clientFd, headerStr.data(), headerStr.size());
        if (!res.body.empty())
        {
            sendAll(clientFd, res.body.data(), res.body.size());
        }
        ::close(clientFd);
    }

    std::filesystem::path resolveWebRoot(const std::string& explicitDir, const char* argv0)
    {
        if (!explicitDir.empty())
        {
            return std::filesystem::path(explicitDir);
        }
        if (std::filesystem::exists("web/index.html"))
        {
            return std::filesystem::path("web");
        }
        std::error_code ec;
        const auto exePath = std::filesystem::weakly_canonical(argv0, ec);
        if (!ec)
        {
            const auto candidate = exePath.parent_path() / "web";
            if (std::filesystem::exists(candidate / "index.html"))
            {
                return candidate;
            }
        }
        return std::filesystem::path("web");
    }
} // namespace

int main(int argc, char* argv[])
{
    std::string host = "127.0.0.1";
    int port = 8080;
    std::string explicitWebDir;

    if (const char* envPort = std::getenv("PORT"))
    {
        try
        {
            const int parsed = std::stoi(envPort);
            if (parsed > 0 && parsed <= 65535) port = parsed;
        }
        catch (...) {}
    }

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if ((arg == "--port" || arg == "-p") && i + 1 < argc)
        {
            port = std::stoi(argv[++i]);
        }
        else if ((arg == "--host" || arg == "-h") && i + 1 < argc)
        {
            host = argv[++i];
        }
        else if (arg == "--web-dir" && i + 1 < argc)
        {
            explicitWebDir = argv[++i];
        }
    }

    const std::filesystem::path webRoot = resolveWebRoot(explicitWebDir, argv[0]);
    if (!std::filesystem::exists(webRoot / "index.html"))
    {
        std::cerr << "Error: Could not find web UI at " << (webRoot / "index.html") << '\n';
        return 1;
    }

    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    const int serverFd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0)
    {
        std::cerr << "Error: Failed to create socket\n";
        return 1;
    }
    gServerFd = serverFd;

    int opt = 1;
    ::setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0)
    {
        std::cerr << "Error: Invalid host address: " << host << '\n';
        ::close(serverFd);
        return 1;
    }

    if (::bind(serverFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
    {
        std::cerr << "Error: Failed to bind " << host << ':' << port << " (port may already be in use)\n";
        ::close(serverFd);
        return 1;
    }

    if (::listen(serverFd, 64) < 0)
    {
        std::cerr << "Error: Failed to listen on socket\n";
        ::close(serverFd);
        return 1;
    }

    std::cout << "Sorting Visualizer C++ Web Server running at http://" << host << ':' << port << '\n'
              << "Serving UI from: " << std::filesystem::weakly_canonical(webRoot).string() << '\n'
              << "Press Ctrl+C to stop.\n" << std::flush;

    while (gRunning.load())
    {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        const int clientFd = ::accept(serverFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientFd < 0)
        {
            if (!gRunning.load()) break;
            continue;
        }
        std::thread(handleClient, clientFd, webRoot).detach();
    }

    ::close(serverFd);
    std::cout << "\nServer stopped.\n";
    return 0;
}
