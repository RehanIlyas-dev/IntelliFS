
#include <iostream>
#include "../src/core/linked_list.h"

using namespace std;

int main()
{
    LinkedList<int> numbers;

    cout << "Inserting elements:" << endl;

    numbers.append(10);
    numbers.append(20);
    numbers.append(30);
    numbers.append(40);

    numbers.display();

    cout << "\nTotal nodes: ";
    cout << numbers.size() << endl;

    cout << "\nElement at index 2: ";
    cout << numbers.get(2) << endl;

    cout << "\nRemoving element at index 1:" << endl;

    numbers.remove(1);

    numbers.display();

    cout << "\nTotal nodes: ";
    cout << numbers.size() << endl;

    cout << "\nChecking empty list: ";
    cout << numbers.isEmpty() << endl;

    cout << "\nTesting copy constructor:" << endl;

    LinkedList<int> copiedNumbers(numbers);

    copiedNumbers.display();

    return 0;
}
