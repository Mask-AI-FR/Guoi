// The small shop of the drawing, with the two changed files it shows.
#pragma once

#include "sandbox.hpp"

namespace guoi::git {

inline std::string make_bakery(const Sandbox& box) {
    const std::string root = box.repository("bakery");
    box.write(root + "/shop/prices.py",
              "\"\"\"Prices are whole cents, so nothing is lost to rounding.\"\"\"\n\nTAX = 0.055\n\n\n"
              "def with_tax(price: int, rate: float = TAX) -> int:\n    \"\"\"Price with tax, in cents.\"\"\"\n    return int(price * (1 + rate))\n\n\n"
              "def label(price: int) -> str:\n    return str(price / 100) + \" \u20ac\"\n");
    box.write(root + "/shop/orders.py",
              "from dataclasses import dataclass\n\n\n@dataclass\nclass Item:\n    name: str\n    price: int  # in cents\n    quantity: int = 1\n\n"
              "    def cost(self) -> int:\n        \"\"\"Price of this line, in cents.\"\"\"\n        return self.price * self.quantity\n\n\n"
              "def total(order: list[Item]) -> int:\n    return sum(item.price for item in order)\n");
    box.write(root + "/README.md", "# Bakery\n");
    box.commit_all(root, "Open the shop");
    box.write(root + "/shop/prices.py",
              "\"\"\"Prices are whole cents, so nothing is lost to rounding.\"\"\"\n\nTAX = 0.055\n\n\n"
              "def with_tax(price: int, rate: float = TAX) -> int:\n    \"\"\"Price with tax, in cents.\"\"\"\n    return round(price * (1 + rate))\n\n\n"
              "def label(price: int) -> str:\n    euros, cents = divmod(price, 100)\n    return f\"{euros},{cents:02d} \u20ac\"\n");
    box.write(root + "/shop/orders.py",
              "from dataclasses import dataclass\n\n\n@dataclass\nclass Item:\n    name: str\n    price: int  # in cents\n    quantity: int = 1\n\n"
              "    def cost(self) -> int:\n        \"\"\"Price of this line, in cents.\"\"\"\n        return self.price * self.quantity\n\n\n"
              "def total(order: list[Item]) -> int:\n    return sum(item.cost() for item in order)\n\n\n"
              "def receipt(order: list[Item]) -> str:\n    lines = [f\"{item.name}  {item.cost()}\" for item in order]\n    return \"\\n\".join(lines)\n");
    return root;
}

} // namespace guoi::git
