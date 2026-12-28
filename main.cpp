#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <memory>
#include <stdexcept>
#include <vector>

// Build on g++ with -std=c++11
static constexpr char versionString[] = "1.3";

void displayTitle()
{
    std::cout << "snap (version " << versionString << ")" << std::endl;
}

void displayUsage()
{
    std::cout << "A utility to patch a binary file into another," << std::endl;
    std::cout << "optionally writing out to a new file." << std::endl << std::endl;
    std::cout << "Usage: " << std::endl;
    std::cout << "        snap <file> <patchfile> <offset> [newfile]" << std::endl << std::endl;
    std::cout << "<offset> is decimal, or hex if prefixed with 0x or & (e.g. 0x1900 or \"&1900\")" << std::endl << std::endl;
}

// Offsets are decimal, or hex if prefixed with 0x or &
size_t parseOffset(const std::string& arg)
{
    std::string digits = arg;
    int base = 10;

    if (arg.compare(0, 2, "0x") == 0 || arg.compare(0, 2, "0X") == 0)
    {
        digits = arg.substr(2);
        base = 16;
    }
    else if (arg.compare(0, 1, "&") == 0)
    {
        digits = arg.substr(1);
        base = 16;
    }

    const char* validDigits = (base == 16) ? "0123456789abcdefABCDEF" : "0123456789";

    if (digits.empty() || digits.find_first_not_of(validDigits) != std::string::npos)
    {
        throw std::invalid_argument("Invalid offset");
    }

    return static_cast<size_t>(std::stoi(digits, nullptr, base));
}

void openFile(std::fstream& file, const std::string& name, std::ios::openmode mode)
{
    file.open(name, mode);

    if (!file)
    {
        const char* access = (mode & std::ios::out) ? " for writing" : "";
        throw std::runtime_error("Cannot open file '" + name + "'" + access);
    }

    // Any failure after opening is unexpected, so throw
    file.exceptions(std::fstream::failbit | std::fstream::badbit);
}

void processFiles(const std::string& src, const std::string& patch, const std::string& dst, size_t offset)
{
    std::fstream srcFile;
    std::fstream patchFile;
    std::fstream dstFile;

    // Only the in-place case needs write access to the original
    std::ios::openmode srcMode = std::ios::binary | std::ios::in | std::ios::ate;

    if (dst.empty())
    {
        srcMode |= std::ios::out;
    }

    openFile(srcFile, src, srcMode);
    openFile(patchFile, patch, std::ios::binary | std::ios::in | std::ios::ate);

    std::streamoff patchFileSize = patchFile.tellg();
    std::streamoff srcFileSize = srcFile.tellg();

    if ((patchFileSize + static_cast<std::streamoff>(offset)) > srcFileSize)
    {
        throw std::runtime_error("Patch exceeds original size");
    }

    std::vector<uint8_t> patchBuffer(static_cast<size_t>(patchFileSize));
    patchFile.seekg(0);
    patchFile.read(reinterpret_cast<char*>(patchBuffer.data()), patchFileSize);

    if (dst.empty())
    {
        srcFile.seekg(offset);
        srcFile.write(reinterpret_cast<char*>(patchBuffer.data()), patchBuffer.size());
    }
    else
    {
        std::vector<uint8_t> srcBuffer(static_cast<size_t>(srcFileSize));
        srcFile.seekg(0);
        srcFile.read(reinterpret_cast<char*>(srcBuffer.data()), srcFileSize);
        std::copy(patchBuffer.begin(), patchBuffer.end(), srcBuffer.begin() + offset);
        openFile(dstFile, dst, std::ios::binary | std::ios::out | std::ios::trunc);
        dstFile.write(reinterpret_cast<char*>(srcBuffer.data()), srcBuffer.size());
        dstFile.close();
    }

    patchFile.close();
    srcFile.close();
}

int main(int argc, char** argv)
{
    std::string inputFile;
    std::string patchFile;
    std::string newFile;
    size_t offset = 0;

    if (argc == 4 || argc == 5)
    {
        inputFile = argv[1];
        patchFile = argv[2];

        try
        {
            offset = parseOffset(argv[3]);
        }
        catch (const std::exception&)
        {
            displayUsage();

            return 1;
        }

        if (argc == 5)
        {
            newFile = argv[4];
        }
    }
    else
    {
        displayTitle();
        displayUsage();

        return 1;
    }

    try
    {
        processFiles(inputFile, patchFile, newFile, offset);

        return 0;
    }
    catch (const std::exception& e)
    {
        std::cout << "Error: " << e.what() << std::endl;
    }

    return 1;
}
