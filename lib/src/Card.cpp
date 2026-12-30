#include "Card.hpp"

namespace poker {

std::ostream &operator<<(std::ostream &output, const Suit suit) {
  switch (suit) {
  case Suit::Unassigned:
    output << "Unassigned";
    break;
  case Suit::Spades:
    output << "Spades";
    break;
  case Suit::Clubs:
    output << "Clubs";
    break;
  case Suit::Diamond:
    output << "Diamond";
    break;
  case Suit::Hearts:
    output << "Hearts";
    break;
  }
  return output;
}

std::ostream &operator<<(std::ostream &output, const Rank rank) {
  switch (rank) {
  case Rank::Unassigned:
    output << "Unassigned";
    break;
  case Rank::Ace:
    output << 'A';
    break;
  case Rank::Ten:
    output << 'T';
    break;
  case Rank::Jack:
    output << 'J';
    break;
  case Rank::Queen:
    output << 'Q';
    break;
  case Rank::King:
    output << 'K';
    break;
  case Rank::Two:
  case Rank::Three:
  case Rank::Four:
  case Rank::Five:
  case Rank::Six:
  case Rank::Seven:
  case Rank::Eight:
  case Rank::Nine:
    output << static_cast<int>(rank);
    break;
  }
  return output;
}

std::ostream &operator<<(std::ostream &output, const Card card) {
  output << card.rank << " of " << card.suit;
  return output;
}

}
