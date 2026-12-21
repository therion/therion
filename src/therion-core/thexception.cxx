#include "thexception.h"

#include <format>

thexception::thexception(const std::string& msg)
    : std::runtime_error(msg), message(msg)
{}

thexception::thexception(const std::string& msg, std::vector<thdiag_object> objects)
    : std::runtime_error(msg), message(msg), info(std::move(objects))
{}

thexception::thexception(const std::string& msg, const std::exception& e)
    : thexception(std::format("{} -- {}", msg, e.what()))
{
    if (const auto* te = dynamic_cast<const thexception*>(&e)) {
        this->message = std::format("{} -- {}", msg, te->message);
        this->info = te->info;
    }
}

thexception::thexception(const thdiag_info& src, const std::string& msg)
    : std::runtime_error(src.text_prefix() + msg), message(msg), info(src)
{}

thexception::thexception(const thdiag_info& src, const std::exception& e)
    : std::runtime_error(src.text_prefix() + e.what()), message(e.what()), info(src)
{
    if (const auto* te = dynamic_cast<const thexception*>(&e)) {
        this->message = te->message;
        if (te->info.has_source) {
            this->info = te->info;
        } else {
            this->info.objects.insert(this->info.objects.end(), te->info.objects.begin(), te->info.objects.end());
        }
    }
}

thexception::thexception(const thdiag_info& src, const std::string& msg, const std::exception& e)
    : thexception(src, thexception(msg, e))
{}

const std::string& thexception::get_message() const
{
    return this->message;
}

const thdiag_info& thexception::get_info() const
{
    return this->info;
}
